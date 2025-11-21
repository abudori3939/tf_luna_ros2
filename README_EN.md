# tf_luna_ros2

[日本語版はこちら / Japanese version is here](README.md)

ROS 2 driver package for Benewake TF-Luna LiDAR sensor.

## Overview

This package provides a ROS 2 driver for the TF-Luna single-point LiDAR sensor from Benewake. The driver efficiently reads distance measurements via UART and publishes them as `sensor_msgs/Range` messages.

## Features

- **Low CPU usage**: Uses blocking I/O instead of polling to minimize CPU overhead
- **High-frequency support**: Handles up to 100Hz update rate with multithreading
- **Configurable parameters**: All sensor settings can be configured via launch file or command line
- **ROS 2 native**: Built with rclpy and follows ROS 2 best practices

## Requirements

### Hardware
- **Sensor**: Benewake TF-Luna LiDAR
- **Interface**: USB-to-Serial converter (FTDI, CH340, etc.)

### Software
- **OS**: Ubuntu 24.04 LTS (Noble)
- **ROS**: ROS 2 Jazzy Jalisco
- **Python**: Python 3.12+
- **Dependencies**:
  - `rclpy`
  - `sensor_msgs`
  - `pyserial` (python3-serial)

## Installation

### 1. Clone the repository

```bash
cd ~/colcon_ws/src
git clone https://github.com/yourusername/tf_luna_ros2.git
```

### 2. Install dependencies

```bash
cd ~/colcon_ws
rosdep install --from-paths src --ignore-src -r -y
```

If `rosdep` doesn't install pyserial, install it manually:

```bash
sudo apt install python3-serial
```

### 3. Build the package

```bash
cd ~/colcon_ws
colcon build --packages-select tf_luna_ros2
```

### 4. Source the workspace

```bash
source ~/colcon_ws/install/setup.bash
```

## Hardware Setup

### Wiring

Connect the TF-Luna sensor to your computer via a USB-to-Serial adapter:

| TF-Luna Pin | USB-Serial Adapter |
|-------------|-------------------|
| RXD         | TXD               |
| TXD         | RXD               |
| GND         | GND               |
| VCC (5V)    | 5V                |

### Permissions

Grant serial port access permissions:

```bash
sudo usermod -a -G dialout $USER
```

Log out and log back in for the changes to take effect.

Verify the device is connected:

```bash
ls -l /dev/ttyUSB*
```

## Usage

### Launch with default parameters

```bash
ros2 launch tf_luna_ros2 luna_launch.py
```

### Launch with custom parameters

```bash
ros2 launch tf_luna_ros2 luna_launch.py port:=/dev/ttyUSB1 baudrate:=115200 frame_id:=lidar_link min_range:=0.3 max_range:=5.0
```

### Run the node directly

```bash
ros2 run tf_luna_ros2 luna_node --ros-args -p port:=/dev/ttyUSB0 -p baudrate:=115200
```

## Parameters

| Parameter   | Type   | Default          | Description                              |
|-------------|--------|------------------|------------------------------------------|
| `port`      | string | `/dev/ttyUSB0`   | Serial port for TF-Luna sensor           |
| `baudrate`  | int    | `115200`         | Baud rate for serial communication       |
| `frame_id`  | string | `tf_luna_link`   | Frame ID for the sensor data             |
| `min_range` | double | `0.2`            | Minimum detection range in meters        |
| `max_range` | double | `8.0`            | Maximum detection range in meters        |

## Published Topics

| Topic        | Type                 | Description                           |
|--------------|----------------------|---------------------------------------|
| `luna_range` | `sensor_msgs/Range`  | Distance measurements from TF-Luna    |

### Range Message Details

- **radiation_type**: `INFRARED` (1)
- **field_of_view**: 0.035 radians (~2 degrees)
- **min_range**: Configurable (default: 0.2 m)
- **max_range**: Configurable (default: 8.0 m)
- **range**: Measured distance in meters

## Architecture

### Threading Model

The driver uses a dual-thread architecture to minimize CPU usage:

1. **Serial Read Thread** (daemon):
   - Runs independently from ROS spin loop
   - Uses blocking I/O with timeout to avoid busy-waiting
   - Searches for frame headers (0x59 0x59) and reads complete frames

2. **Main Thread**:
   - Handles ROS callbacks and message publishing
   - Receives processed data from the serial thread

### Data Flow

```
TF-Luna Sensor → Serial Port → Read Thread (blocking I/O) → Frame Processing → Publisher → /luna_range topic
```

### QoS Settings

The publisher uses `BEST_EFFORT` reliability policy, which is appropriate for high-frequency sensor data where the latest measurement is more important than guaranteed delivery.

## TF-Luna Protocol

The TF-Luna sensor outputs 9-byte frames at 100Hz:

| Byte | Description          |
|------|----------------------|
| 0    | Header (0x59)        |
| 1    | Header (0x59)        |
| 2    | Distance Low Byte    |
| 3    | Distance High Byte   |
| 4    | Strength Low Byte    |
| 5    | Strength High Byte   |
| 6    | Temperature Low Byte |
| 7    | Temperature High Byte|
| 8    | Checksum             |

Distance is in centimeters (little-endian).

## Troubleshooting

### Serial port not found

```bash
# Check if device is connected
ls -l /dev/ttyUSB*

# Check kernel messages
dmesg | grep tty
```

### Permission denied error

```bash
# Add user to dialout group
sudo usermod -a -G dialout $USER

# Or temporarily change permissions (not recommended)
sudo chmod 666 /dev/ttyUSB0
```

### No data being published

1. Verify sensor is powered (5V, sufficient current)
2. Check RX/TX connections (they should be crossed)
3. Verify baud rate matches sensor configuration (default: 115200)
4. Check ROS 2 node is running: `ros2 node list`
5. Check topic is publishing: `ros2 topic echo /luna_range`

### High CPU usage

This should not occur with the default implementation. If you experience high CPU usage:

1. Verify the code is using `serial.Serial` with `timeout` parameter
2. Ensure the read thread is using blocking reads (`ser.read(n)`)
3. Check that no busy-wait loops exist in the code

## Development

### Running tests

```bash
cd ~/colcon_ws
colcon test --packages-select tf_luna_ros2
colcon test-result --verbose
```

### Code style

This package follows ROS 2 Python style guidelines:

```bash
# Check code style
ament_flake8 tf_luna_ros2
ament_pep257 tf_luna_ros2
```

## License

This project is licensed under the Apache License 2.0 - see the [LICENSE](LICENSE) file for details.

## Contributing

Contributions are welcome! Please feel free to submit a Pull Request.

## References

- [TF-Luna Datasheet](https://www.benewake.com/en/tfmini-s.html)
- [ROS 2 Documentation](https://docs.ros.org/en/jazzy/)
- [sensor_msgs/Range](http://docs.ros.org/en/api/sensor_msgs/html/msg/Range.html)

## Author

Maintained by Abudori

## Acknowledgments

- Benewake for the TF-Luna sensor
- ROS 2 community for the framework and tools
