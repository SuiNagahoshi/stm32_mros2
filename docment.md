# STMコード詳細解説（NUCLEO-H723ZG / DS4有線入力 / UDP送信）

この文書は、STM32や組み込み開発の経験がない新人向けに、**このプロジェクトで実際に動いているSTM側コード**を具体的に説明するための資料です。

対象は以下です。
- FreeRTOS/ROSを使わないベアメタル構成
- NUCLEO-H723ZGでUSB HostとしてDualShock4を有線接続
- Ethernet(LwIP NO_SYS)でPCへUDP送信

---

## 1. システム全体像

このファームウェアは、1本のメインループで以下3つを順番に回しています。

1. USB Host処理（DS4から入力取得）
2. Ethernet/LwIP処理（受信処理・タイマ処理・リンク監視）
3. 10msごとのUDP送信（取得済み入力をPCへ送信）

重要なのは、**OSタスク切り替えではなく、自分で順番に呼ぶ**設計になっている点です。

---

## 2. 起動シーケンス（`Core/Src/main.c`）

### 2.1 `main()` の役割
`main()` はMCU起動後の入口です。現在の処理順は次です。

1. `MPU_Config()`
2. `SCB_EnableICache()`, `SCB_EnableDCache()`
3. `HAL_Init()`
4. `SystemClock_Config()`
5. 周辺初期化（GPIO/UART/FDCAN）
6. `app_init()`
7. `while(1) { app_poll(); }`

### 2.2 なぜこの順序か
- MPU/Cacheはメモリアクセス性能とDMAの安全性に関係するため、早期設定が必要です。
- `HAL_Init()` はHAL内部の基準初期化（tick等）です。
- クロック設定後に周辺を有効化しないと、期待周波数で動きません。
- 最後にアプリ層初期化して無限ループへ入ります。

### 2.3 `SystemClock_Config()`
この関数ではPLL設定を行い、CPU/AHB/APBのクロックを確定します。
- HSE(外部クロック)を元にPLL生成
- CPUと各バス分周を設定

クロックが誤ると、UARTボーレートずれ、USB不安定、ETHタイミング異常などが発生します。

### 2.4 `MPU_Config()`
MPU（Memory Protection Unit）は、メモリ領域の属性を指定します。
- キャッシュ可否
- 実行可否
- アクセス権

ETH DMAで使う領域はキャッシュ整合性が問題になりやすいため、MPU/リンカ配置とセットで理解が必要です。

---

## 3. アプリ統合層（`Core/driver/app_main.c`）

このファイルは「全体の進行管理」です。

### 3.1 `app_init()`
実行内容:
1. `MX_LWIP_Init()`
2. `usb_ds4_host_init()`
3. `udp_telemetry_init()`
4. 初期tick保持

つまり、通信スタックを先に立ち上げ、次に入出力モジュールを初期化します。

### 3.2 `app_poll()`
毎ループ実行される処理:
1. `usb_ds4_host_process()`
2. `MX_LWIP_Process()`
3. 10ms経過判定
4. `usb_ds4_get_state()` で最新入力取得
5. `udp_telemetry_send()`

この方式では、`app_poll()` の実行周期が乱れると送信周期も乱れます。将来的に負荷が増えた場合、周期監視（実測周期ログ）を追加するのが定石です。

---

## 4. DS4入力取得層（`Core/driver/usb_ds4_host.c`）

### 4.1 役割
- USB Hostスタック初期化
- HIDクラス登録
- HID受信イベントからDS4レポートを取り出し
- 自前の `ds4_state_t` へデコード

### 4.2 主なグローバル状態
- `static USBH_HandleTypeDef s_usb_host;`
  - USB Hostコアのハンドル
- `static ds4_state_t s_state;`
  - 最新入力状態（接続状態、ボタンbit、スティック値、L2/R2）

### 4.3 `usb_ds4_host_init()`
順序:
1. `USBH_Init()`
2. `USBH_RegisterClass(..., USBH_HID_CLASS)`
3. `USBH_Start()`

ここで失敗したら `Error_Handler()` へ落とす設計です。

### 4.4 `usb_ds4_host_process()`
`USBH_Process(&s_usb_host)` を回し、USB Hostステートマシンを進めます。
ベアメタルではこれを呼ばない限り進行しません。

### 4.5 接続イベント処理 `usb_host_user_process()`
`HOST_USER_CONNECTION`, `HOST_USER_DISCONNECTION`, `HOST_USER_CLASS_ACTIVE` を受け取り、`s_state.connected` や状態初期化を行います。

### 4.6 HIDイベント処理 `USBH_HID_EventCallback()`
この関数はUSB Host HIDライブラリから呼ばれます。

処理:
1. `phost/pActiveClass/pData` のNULLチェック
2. HID FIFOからレポートを `USBH_HID_FifoRead()` で取得
3. `parse_ds4_report()` へ渡す

### 4.7 DS4レポート解析 `parse_ds4_report()`
防御処理:
- `len < 10` は破棄
- `report[0] != 0x01`（レポートID想定外）は破棄

デコード内容:
- `report[1..4]` → `lx, ly, rx, ry`
- `report[5..7]` のビット群 → ボタンbitfield
- `report[8], report[9]` → `l2, r2`

十字キーは `decode_dpad()` で0〜7値を方向bitに展開しています。

### 4.8 `ds4_state_t` 形式（`usb_ds4_host.h`）
- `connected` : 接続状態
- `buttons` : 32bitビットフラグ
- `lx, ly, rx, ry` : 0〜255
- `l2, r2` : 0〜255

この構造体が、プロジェクト内での「標準入力データ」です。

---

## 5. USB Host低レイヤ（`Core/Src/usbh_conf.c`, `Core/Inc/usbh_conf.h`）

この層は「USB Hostライブラリ」と「STM32 HAL HCDドライバ」を接続する部分です。

### 5.1 何をしているか
- OTG_HSピン・クロック・割り込み設定（`HAL_HCD_MspInit`）
- HCDの初期化パラメータ設定（`USBH_LL_Init`）
- USBイベントコールバック中継
  - SOF/Connect/Disconnect/Port Enabled/Port Disabled

### 5.2 重要設定
`USBH_LL_Init` 内:
- `hhcd_USB_OTG_HS.Instance = USB_OTG_HS`
- `phy_itface = HCD_PHY_EMBEDDED`
- `speed = HCD_SPEED_FULL`

ここがハードと合わないと、デバイス認識しません。

### 5.3 割り込み経路
- `OTG_HS_IRQn` 発生
- `Core/Src/stm32h7xx_it.c` の `OTG_HS_IRQHandler()`
- `HAL_HCD_IRQHandler(&hhcd_USB_OTG_HS)`
- USB Hostライブラリへイベント伝搬

---

## 6. Ethernet/LwIP層

### 6.1 設定方針（`LWIP/Target/lwipopts.h`）
このプロジェクトはNO_SYS構成です。

主要定義:
- `WITH_RTOS 0`
- `NO_SYS 1`
- `LWIP_NETCONN 0`
- `LWIP_SOCKET 0`
- `LWIP_TCP 0`
- `LWIP_UDP 1`

意味:
- OS抽象層なし
- BSDソケットAPIなし
- Raw API中心
- UDP専用の軽量構成

### 6.2 `MX_LWIP_Init()`（`LWIP/App/lwip.c`）
処理:
1. 固定IP設定（192.168.0.103）
2. `lwip_init()`
3. `netif_add(..., ethernetif_init, ethernet_input)`
4. `netif_set_default()`
5. リンク状態チェック/コールバック設定

### 6.3 `MX_LWIP_Process()`
毎ループ処理:
1. `ethernetif_input(&gnetif)` で受信取り込み
2. `sys_check_timeouts()` でLwIP内部タイマ進行
3. 100ms周期で `ethernet_link_check_state()`

NO_SYSではこの関数を止めると通信が止まります。

### 6.4 `ethernetif.c` の役割
- ETH MAC/DMA初期化
- RX/TXバッファ管理
- PHY(LAN8742)操作
- 受信パケットをLwIPへ渡す

重要関数:
- `ethernetif_init()` : netif初期化
- `low_level_init()` : HAL_ETH初期化
- `low_level_input()` / `ethernetif_input()` : 受信処理
- `low_level_output()` : 送信処理
- `ethernet_link_check_state()` : PHYリンク監視

### 6.5 キャッシュとDMA
`HAL_ETH_RxLinkCallback()` に `SCB_InvalidateDCache_by_Addr()` があり、DMAが書いたメモリをCPUが古いキャッシュで読まないようにしています。

この処理を誤ると「受信データが化ける」「時々だけ失敗する」など再現性の低い不具合になります。

---

## 7. UDP送信層（`Core/driver/udp_telemetry.c`）

### 7.1 役割
`ds4_state_t` を固定長24バイトに詰め、PCへUDP送信します。

### 7.2 初期化 `udp_telemetry_init()`
- `udp_new_ip_type(IPADDR_TYPE_V4)` でUDP PCB生成
- 宛先IPを `192.168.0.2` に設定
- 連番/エラーカウンタ初期化

### 7.3 送信 `udp_telemetry_send()`
1. 入力とPCBのNULLチェック
2. `pbuf_alloc()` で送信用バッファ確保
3. 24バイトpayloadを構築
4. CRC16(CCITT)計算
5. `udp_sendto()`
6. `pbuf_free()`

### 7.4 ペイロードフォーマット（24 bytes）
- `[0..1]` : magic `'D' '4'`
- `[2]` : version
- `[3]` : connected flag
- `[4..7]` : sequence (LE)
- `[8..11]` : buttons (LE)
- `[12]` : lx
- `[13]` : ly
- `[14]` : rx
- `[15]` : ry
- `[16]` : l2
- `[17]` : r2
- `[18..21]` : reserved
- `[22..23]` : crc16 (LE)

### 7.5 連番 `s_seq`
送信成功時のみインクリメントします。PC側では欠落検出に使えます。

### 7.6 エラー扱い
`udp_sendto()` 失敗や `pbuf_alloc()` 失敗時は `s_tx_errors` を加算します。致命停止はしません（継続運転重視）。

---

## 8. 割り込みファイル（`Core/Src/stm32h7xx_it.c`）

現在重要なIRQ:
- `ETH_IRQHandler()` → `HAL_ETH_IRQHandler(&heth)`
- `OTG_HS_IRQHandler()` → `HAL_HCD_IRQHandler(&hhcd_USB_OTG_HS)`

ポイント:
- USB/ETHは割り込みでイベントを拾う
- ただし上位処理（状態機械進行）は `app_poll()` 側で回している

---

## 9. ビルド構成（`CMakeLists.txt`, `cmake/stm32cubemx/CMakeLists.txt`）

### 9.1 現在の構成
- FreeRTOSリンクなし
- embeddedRTPSリンクなし
- 主要ライブラリ:
  - `STM32_Drivers`
  - `LwIP`
  - `USBH`

### 9.2 アプリソース
- `Core/driver/app_main.c`
- `Core/driver/usb_ds4_host.c`
- `Core/driver/udp_telemetry.c`

### 9.3 依存導入
- `Drivers/STM32H7xx_HAL_Driver`
- `Drivers/CMSIS`
- `Drivers/BSP/Components/lan8742`
- `Middlewares/ST/STM32_USB_Host_Library`

---

## 10. 実行時データフロー（入力から送信まで）

1. DS4をUSBで接続
2. OTG_HS割り込みを契機にUSB Host状態が進行
3. HIDイベント発生時に `USBH_HID_EventCallback()` が呼ばれる
4. HID FIFOからレポートを取り出し、`s_state` 更新
5. `app_poll()` が10msごとに `s_state` を取得
6. `udp_telemetry_send()` が24バイト化してPCへ送信

---

## 11. 用語解説（このプロジェクトで必要な最小限）

- **HAL**
  - ST提供のハードウェア抽象化ライブラリ。レジスタ直叩きより可読性・移植性を高める。

- **HCD (Host Controller Driver)**
  - USBホストコントローラの低レイヤドライバ。OTG_HS周辺を制御する。

- **USB Hostライブラリ**
  - HCDの上位で、列挙（Enumeration）やクラス処理（HIDなど）を行う。

- **HID**
  - Human Interface Device。キーボード/マウス/ゲームパッドで使うUSBクラス。

- **Report**
  - HIDデバイスが送る入力データのバイト列。レイアウトを知ってデコードする必要がある。

- **LwIP**
  - 軽量TCP/IPスタック。組み込みでEthernet通信を実装するためのミドルウェア。

- **NO_SYS**
  - LwIPをOSなしで使うモード。`sys_check_timeouts()` 等をメインループで呼ぶ。

- **Raw API**
  - LwIPの低レベルAPI。ソケットより軽量で組み込み向き。

- **UDP PCB**
  - UDP通信の制御ブロック。送受信設定のハンドル。

- **pbuf**
  - LwIPのパケットバッファ構造体。

- **DMA**
  - CPUを介さず周辺とメモリを転送する仕組み。

- **D-Cache Invalidate**
  - DMAが更新したメモリをCPUが正しく読むために、古いキャッシュを無効化する操作。

- **PHY**
  - Ethernet物理層チップ。ここではLAN8742。

---

## 12. 変更時に壊しやすいポイント

1. `app_poll()` から `usb_ds4_host_process()` や `MX_LWIP_Process()` を外す
- USBやEthernetが止まる。

2. `lwipopts.h` を不用意に変更
- `NO_SYS`, `LWIP_SOCKET`, `LWIP_NETCONN`, `LWIP_TCP` の整合が崩れる。

3. `ethernetif.c` のキャッシュ関連を削除
- 稀発の通信異常が出る。

4. USB IRQ配線の変更ミス
- `OTG_HS_IRQHandler()` と `HAL_HCD_IRQHandler()` の接続が切れるとHID取得不能。

5. DS4レポート前提の変更
- `parse_ds4_report()` のオフセットを間違えると入力が全てずれる。

---

## 13. 実機デバッグで最初に見るべき項目

1. UARTログで `app_init` 完了が出るか
2. DS4接続時に `connected` が1になるか
3. PC側でUDP受信（`192.168.0.2:5005`）できるか
4. `seq` が単調増加するか
5. スティック操作で `lx/ly/rx/ry` が変化するか
6. ボタン押下で `buttons` のビットが変わるか

---

## 14. 現時点の設計上の制約（把握しておくべき点）

- DS4以外のHIDデバイスを接続しても、現状はDS4形式として解析を試みる。
- Bluetooth接続は未対応（USB有線のみ）。
- 送信先IP/Portはコード固定（設定ファイル化は未実施）。
- 入力フィールドは基本入力のみ（ジャイロ、タッチ座標は未使用）。

---

## 15. まず読む順番（新人向け）

1. `Core/Src/main.c`
2. `Core/driver/app_main.c`
3. `Core/driver/usb_ds4_host.h` → `usb_ds4_host.c`
4. `Core/driver/udp_telemetry.h` → `udp_telemetry.c`
5. `LWIP/App/lwip.c`
6. `LWIP/Target/ethernetif.c`
7. `Core/Src/usbh_conf.c`
8. `cmake/stm32cubemx/CMakeLists.txt`

この順序で読むと、「起動→入力→送信→下位ドライバ→ビルド」の流れで理解できます。
