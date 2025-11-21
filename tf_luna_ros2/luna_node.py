#!/usr/bin/env python3

import rclpy
from rclpy.node import Node
from rclpy.qos import QoSProfile, ReliabilityPolicy
from sensor_msgs.msg import Range
import serial
import threading
import struct


class LunaNode(Node):
    def __init__(self):
        super().__init__('luna_node')

        # Declare parameters
        self.declare_parameter('port', '/dev/ttyUSB0')
        self.declare_parameter('baudrate', 115200)
        self.declare_parameter('frame_id', 'tf_luna_link')
        self.declare_parameter('min_range', 0.2)
        self.declare_parameter('max_range', 8.0)

        # Get parameters
        self.port = self.get_parameter('port').get_parameter_value().string_value
        self.baudrate = self.get_parameter('baudrate').get_parameter_value().integer_value
        self.frame_id = self.get_parameter('frame_id').get_parameter_value().string_value
        self.min_range = self.get_parameter('min_range').get_parameter_value().double_value
        self.max_range = self.get_parameter('max_range').get_parameter_value().double_value

        self.get_logger().info(f'Opening serial port {self.port} at {self.baudrate} baud')

        # Setup QoS for high-frequency sensor data
        qos_profile = QoSProfile(depth=10)
        qos_profile.reliability = ReliabilityPolicy.BEST_EFFORT

        # Create publisher
        self.publisher = self.create_publisher(Range, 'luna_range', qos_profile)

        # Initialize serial connection with timeout for blocking reads
        try:
            self.ser = serial.Serial(
                port=self.port,
                baudrate=self.baudrate,
                timeout=1.0  # Blocking read with 1 second timeout
            )
            self.get_logger().info(f'Successfully opened {self.port}')
        except serial.SerialException as e:
            self.get_logger().error(f'Failed to open serial port: {e}')
            raise

        # Thread control
        self.running = True

        # Start serial read thread (daemon=True ensures it exits when main thread exits)
        self.read_thread = threading.Thread(target=self._serial_read_loop, daemon=True)
        self.read_thread.start()

        self.get_logger().info('TF-Luna node started')

    def _serial_read_loop(self):
        """
        Serial reading loop running in a separate thread.
        Uses blocking I/O to minimize CPU usage.
        """
        while self.running:
            try:
                # Look for header bytes (0x59, 0x59) using blocking read
                byte1 = self.ser.read(1)
                if len(byte1) == 0:  # Timeout occurred
                    continue

                if byte1[0] == 0x59:
                    byte2 = self.ser.read(1)
                    if len(byte2) == 0:
                        continue

                    if byte2[0] == 0x59:
                        # Found header, read remaining 7 bytes
                        data = self.ser.read(7)
                        if len(data) == 7:
                            self._process_frame(byte1 + byte2 + data)

            except serial.SerialException as e:
                self.get_logger().error(f'Serial read error: {e}')
                break
            except Exception as e:
                self.get_logger().error(f'Unexpected error in read loop: {e}')

    def _process_frame(self, frame):
        """
        Process a complete 9-byte TF-Luna frame.
        Frame format:
        [0-1]: Header (0x59, 0x59)
        [2-3]: Distance in cm (low byte, high byte)
        [4-5]: Signal strength (low byte, high byte)
        [6-7]: Temperature (low byte, high byte) - not used
        [8]:   Checksum
        """
        # Verify checksum
        checksum = sum(frame[0:8]) & 0xFF
        if checksum != frame[8]:
            self.get_logger().warning('Checksum mismatch, discarding frame')
            return

        # Extract distance (cm) - little endian
        dist_cm = struct.unpack('<H', frame[2:4])[0]

        # Extract signal strength - little endian
        strength = struct.unpack('<H', frame[4:6])[0]

        # Convert distance from cm to meters
        dist_m = dist_cm / 100.0

        # Create and publish Range message
        msg = Range()
        msg.header.stamp = self.get_clock().now().to_msg()
        msg.header.frame_id = self.frame_id
        msg.radiation_type = Range.INFRARED
        msg.field_of_view = 0.035  # Approximately 2 degrees
        msg.min_range = self.min_range
        msg.max_range = self.max_range
        msg.range = dist_m

        self.publisher.publish(msg)

        # Log occasionally for debugging (every 100 messages = ~1 second at 100Hz)
        if not hasattr(self, '_msg_count'):
            self._msg_count = 0
        self._msg_count += 1
        if self._msg_count % 100 == 0:
            self.get_logger().info(
                f'Range: {dist_m:.3f}m ({dist_cm}cm), Strength: {strength}',
                throttle_duration_sec=1.0
            )

    def destroy_node(self):
        """Clean up resources on node shutdown"""
        self.get_logger().info('Shutting down TF-Luna node')
        self.running = False
        if self.read_thread.is_alive():
            self.read_thread.join(timeout=2.0)
        if hasattr(self, 'ser') and self.ser.is_open:
            self.ser.close()
        super().destroy_node()


def main(args=None):
    rclpy.init(args=args)

    node = None
    try:
        node = LunaNode()
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    except Exception as e:
        if node:
            node.get_logger().error(f'Exception in main: {e}')
    finally:
        if node:
            node.destroy_node()
        rclpy.shutdown()


if __name__ == '__main__':
    main()
