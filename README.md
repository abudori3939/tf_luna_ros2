# tf_luna_ros2

[English version is here / 英語版はこちら](README_EN.md)

ROS 2用のBenewake TF-Luna LiDARセンサードライバパッケージです。

## 概要

このパッケージは、BenewakeのTF-Lunaシングルポイント LiDARセンサー用のROS 2ドライバを提供します。UART経由で距離測定データを効率的に読み取り、`sensor_msgs/Range`メッセージとして配信します。

## 特徴

- **低CPU負荷**: ポーリングではなくブロッキングI/Oを使用してCPUオーバーヘッドを最小化
- **高周波対応**: マルチスレッディングにより最大100Hzの更新レートに対応
- **パラメータ設定可能**: すべてのセンサー設定をlaunchファイルまたはコマンドラインから設定可能
- **ROS 2ネイティブ**: rclpyで構築され、ROS 2のベストプラクティスに従っています

## 動作環境

### ハードウェア
- **センサー**: Benewake TF-Luna LiDAR
- **インターフェース**: USB-シリアル変換器（FTDI、CH340など）

### ソフトウェア
- **OS**: Ubuntu 24.04 LTS (Noble)
- **ROS**: ROS 2 Jazzy Jalisco
- **Python**: Python 3.12+
- **依存関係**:
  - `rclpy`
  - `sensor_msgs`
  - `pyserial` (python3-serial)

## インストール

### 1. リポジトリのクローン

```bash
cd ~/colcon_ws/src
git clone https://github.com/yourusername/tf_luna_ros2.git
```

### 2. 依存関係のインストール

```bash
cd ~/colcon_ws
rosdep install --from-paths src --ignore-src -r -y
```

`rosdep`がpyserialをインストールしない場合は、手動でインストールしてください：

```bash
sudo apt install python3-serial
```

### 3. パッケージのビルド

```bash
cd ~/colcon_ws
colcon build --packages-select tf_luna_ros2
```

### 4. ワークスペースのソース

```bash
source ~/colcon_ws/install/setup.bash
```

## ハードウェアのセットアップ

### 配線

USB-シリアルアダプタを使用してTF-Lunaセンサーをコンピュータに接続します：

| TF-Lunaピン | USB-シリアルアダプタ |
|-------------|---------------------|
| RXD         | TXD                 |
| TXD         | RXD                 |
| GND         | GND                 |
| VCC (5V)    | 5V                  |

### パーミッション設定

シリアルポートへのアクセス権限を付与します：

```bash
sudo usermod -a -G dialout $USER
```

変更を反映するため、一度ログアウトして再度ログインしてください。

デバイスが接続されていることを確認します：

```bash
ls -l /dev/ttyUSB*
```

## 使用方法

### デフォルトパラメータで起動

```bash
ros2 launch tf_luna_ros2 luna_launch.py
```

### カスタムパラメータで起動

```bash
ros2 launch tf_luna_ros2 luna_launch.py port:=/dev/ttyUSB1 baudrate:=115200 frame_id:=lidar_link min_range:=0.3 max_range:=5.0
```

### ノードを直接実行

```bash
ros2 run tf_luna_ros2 luna_node --ros-args -p port:=/dev/ttyUSB0 -p baudrate:=115200
```

## パラメータ

| パラメータ名 | 型     | デフォルト値      | 説明                                    |
|-------------|--------|------------------|----------------------------------------|
| `port`      | string | `/dev/ttyUSB0`   | TF-Lunaセンサーのシリアルポート          |
| `baudrate`  | int    | `115200`         | シリアル通信のボーレート                 |
| `frame_id`  | string | `tf_luna_link`   | センサーデータのフレームID               |
| `min_range` | double | `0.2`            | 最小検出範囲（メートル）                 |
| `max_range` | double | `8.0`            | 最大検出範囲（メートル）                 |

## 配信トピック

| トピック名    | 型                  | 説明                              |
|--------------|---------------------|-----------------------------------|
| `luna_range` | `sensor_msgs/Range` | TF-Lunaからの距離測定データ         |

### Rangeメッセージの詳細

- **radiation_type**: `INFRARED` (1)
- **field_of_view**: 0.035ラジアン（約2度）
- **min_range**: 設定可能（デフォルト: 0.2 m）
- **max_range**: 設定可能（デフォルト: 8.0 m）
- **range**: 測定距離（メートル単位）

## アーキテクチャ

### スレッドモデル

ドライバはCPU使用率を最小化するためにデュアルスレッドアーキテクチャを使用しています：

1. **シリアル読み取りスレッド**（daemon）:
   - ROSのspinループとは独立して実行
   - タイムアウト付きブロッキングI/Oを使用してビジーウェイトを回避
   - フレームヘッダー（0x59 0x59）を検索し、完全なフレームを読み取り

2. **メインスレッド**:
   - ROSコールバックとメッセージ配信を処理
   - シリアルスレッドから処理されたデータを受信

### データフロー

```
TF-Lunaセンサー → シリアルポート → 読み取りスレッド（ブロッキングI/O） → フレーム処理 → パブリッシャー → /luna_rangeトピック
```

### QoS設定

パブリッシャーは`BEST_EFFORT`信頼性ポリシーを使用します。これは、配信保証よりも最新の測定値が重要な高周波センサーデータに適しています。

## TF-Lunaプロトコル

TF-Lunaセンサーは100Hzで9バイトのフレームを出力します：

| バイト | 説明                |
|--------|---------------------|
| 0      | ヘッダー（0x59）     |
| 1      | ヘッダー（0x59）     |
| 2      | 距離 下位バイト      |
| 3      | 距離 上位バイト      |
| 4      | 信号強度 下位バイト  |
| 5      | 信号強度 上位バイト  |
| 6      | 温度 下位バイト      |
| 7      | 温度 上位バイト      |
| 8      | チェックサム         |

距離はセンチメートル単位（リトルエンディアン）です。

## トラブルシューティング

### シリアルポートが見つからない

```bash
# デバイスが接続されているか確認
ls -l /dev/ttyUSB*

# カーネルメッセージを確認
dmesg | grep tty
```

### パーミッションエラー

```bash
# ユーザーをdialoutグループに追加
sudo usermod -a -G dialout $USER

# または一時的にパーミッションを変更（非推奨）
sudo chmod 666 /dev/ttyUSB0
```

### データが配信されない

1. センサーに電源が供給されているか確認（5V、十分な電流）
2. RX/TX接続を確認（クロス接続されている必要があります）
3. ボーレートがセンサー設定と一致しているか確認（デフォルト: 115200）
4. ROS 2ノードが実行されているか確認: `ros2 node list`
5. トピックが配信されているか確認: `ros2 topic echo /luna_range`

### CPU使用率が高い

デフォルトの実装では発生しないはずです。高いCPU使用率が発生する場合：

1. コードが`timeout`パラメータ付きで`serial.Serial`を使用しているか確認
2. 読み取りスレッドがブロッキング読み込み（`ser.read(n)`）を使用しているか確認
3. コード内にビジーウェイトループが存在しないか確認

## 開発

### テストの実行

```bash
cd ~/colcon_ws
colcon test --packages-select tf_luna_ros2
colcon test-result --verbose
```

### コードスタイル

このパッケージはROS 2 Pythonスタイルガイドラインに従っています：

```bash
# コードスタイルのチェック
ament_flake8 tf_luna_ros2
ament_pep257 tf_luna_ros2
```

## ライセンス

このプロジェクトはApache License 2.0の下でライセンスされています。詳細は[LICENSE](LICENSE)ファイルを参照してください。

## コントリビューション

コントリビューションを歓迎します！プルリクエストをお気軽に提出してください。

## 参考資料

- [TF-Lunaデータシート](https://www.benewake.com/en/tfmini-s.html)
- [ROS 2ドキュメント](https://docs.ros.org/en/jazzy/)
- [sensor_msgs/Range](http://docs.ros.org/en/api/sensor_msgs/html/msg/Range.html)

## 作者

Maintained by Abudori

## 謝辞

- Benewakeの TF-Lunaセンサー
- ROS 2コミュニティのフレームワークとツール
