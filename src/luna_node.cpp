// Copyright 2025 Abudori
// Licensed under the Apache License, Version 2.0

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <atomic>

#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/range.hpp"

class LunaNode : public rclcpp::Node
{
public:
  LunaNode()
  : Node("luna_node"),
    running_(false),
    msg_count_(0)
  {
    // Declare parameters
    this->declare_parameter<std::string>("port", "/dev/ttyUSB0");
    this->declare_parameter<int>("baudrate", 115200);
    this->declare_parameter<std::string>("frame_id", "tf_luna_link");
    this->declare_parameter<double>("min_range", 0.2);
    this->declare_parameter<double>("max_range", 8.0);

    // Get parameters
    port_ = this->get_parameter("port").as_string();
    baudrate_ = this->get_parameter("baudrate").as_int();
    frame_id_ = this->get_parameter("frame_id").as_string();
    min_range_ = this->get_parameter("min_range").as_double();
    max_range_ = this->get_parameter("max_range").as_double();

    RCLCPP_INFO(this->get_logger(), "Opening serial port %s at %d baud",
                port_.c_str(), baudrate_);

    // Setup QoS for high-frequency sensor data
    auto qos = rclcpp::QoS(rclcpp::KeepLast(10));
    qos.best_effort();

    // Create publisher
    publisher_ = this->create_publisher<sensor_msgs::msg::Range>("luna_range", qos);

    // Open serial port
    serial_fd_ = open_serial_port(port_, baudrate_);
    if (serial_fd_ < 0) {
      RCLCPP_ERROR(this->get_logger(), "Failed to open serial port: %s", port_.c_str());
      throw std::runtime_error("Failed to open serial port");
    }

    RCLCPP_INFO(this->get_logger(), "Successfully opened %s", port_.c_str());

    // Start serial read thread
    running_ = true;
    read_thread_ = std::thread(&LunaNode::serial_read_loop, this);

    RCLCPP_INFO(this->get_logger(), "TF-Luna node started");
  }

  ~LunaNode()
  {
    RCLCPP_INFO(this->get_logger(), "Shutting down TF-Luna node");
    running_ = false;
    if (read_thread_.joinable()) {
      read_thread_.join();
    }
    if (serial_fd_ >= 0) {
      close(serial_fd_);
    }
  }

private:
  int open_serial_port(const std::string& port, int baudrate)
  {
    int fd = open(port.c_str(), O_RDWR | O_NOCTTY);
    if (fd < 0) {
      return -1;
    }

    struct termios tty;
    if (tcgetattr(fd, &tty) != 0) {
      close(fd);
      return -1;
    }

    // Set baud rate
    speed_t speed;
    switch (baudrate) {
      case 9600:   speed = B9600;   break;
      case 19200:  speed = B19200;  break;
      case 38400:  speed = B38400;  break;
      case 57600:  speed = B57600;  break;
      case 115200: speed = B115200; break;
      default:     speed = B115200; break;
    }
    cfsetispeed(&tty, speed);
    cfsetospeed(&tty, speed);

    // 8N1 mode
    tty.c_cflag &= ~PARENB;  // No parity
    tty.c_cflag &= ~CSTOPB;  // 1 stop bit
    tty.c_cflag &= ~CSIZE;
    tty.c_cflag |= CS8;      // 8 bits per byte
    tty.c_cflag &= ~CRTSCTS; // No hardware flow control
    tty.c_cflag |= CREAD | CLOCAL; // Turn on READ & ignore ctrl lines

    // Non-canonical mode (raw input)
    tty.c_lflag &= ~ICANON;
    tty.c_lflag &= ~ECHO;
    tty.c_lflag &= ~ECHOE;
    tty.c_lflag &= ~ECHONL;
    tty.c_lflag &= ~ISIG;

    tty.c_iflag &= ~(IXON | IXOFF | IXANY); // No software flow control
    tty.c_iflag &= ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL);

    tty.c_oflag &= ~OPOST;
    tty.c_oflag &= ~ONLCR;

    // Blocking read with timeout (1 second)
    // VTIME: timeout in deciseconds (10 = 1.0s)
    // VMIN: minimum number of bytes to read (0 = return immediately when data available)
    tty.c_cc[VTIME] = 10;
    tty.c_cc[VMIN] = 0;

    if (tcsetattr(fd, TCSANOW, &tty) != 0) {
      close(fd);
      return -1;
    }

    return fd;
  }

  void serial_read_loop()
  {
    uint8_t buffer[9];

    while (running_) {
      try {
        // Look for header bytes (0x59, 0x59) using blocking read
        uint8_t byte1;
        ssize_t n = read(serial_fd_, &byte1, 1);
        if (n <= 0) {
          continue;  // Timeout or error
        }

        if (byte1 == 0x59) {
          uint8_t byte2;
          n = read(serial_fd_, &byte2, 1);
          if (n <= 0) {
            continue;
          }

          if (byte2 == 0x59) {
            // Found header, read remaining 7 bytes
            buffer[0] = byte1;
            buffer[1] = byte2;

            size_t total_read = 0;
            while (total_read < 7 && running_) {
              n = read(serial_fd_, &buffer[2 + total_read], 7 - total_read);
              if (n > 0) {
                total_read += n;
              } else if (n < 0) {
                RCLCPP_ERROR(this->get_logger(), "Serial read error");
                break;
              }
            }

            if (total_read == 7) {
              process_frame(buffer);
            }
          }
        }
      } catch (const std::exception& e) {
        RCLCPP_ERROR(this->get_logger(), "Exception in read loop: %s", e.what());
      }
    }
  }

  void process_frame(const uint8_t* frame)
  {
    // Verify checksum
    uint8_t checksum = 0;
    for (int i = 0; i < 8; i++) {
      checksum += frame[i];
    }

    if (checksum != frame[8]) {
      RCLCPP_WARN_THROTTLE(this->get_logger(), *this->get_clock(), 1000,
                           "Checksum mismatch, discarding frame");
      return;
    }

    // Extract distance (cm) - little endian
    uint16_t dist_cm = static_cast<uint16_t>(frame[2]) |
                       (static_cast<uint16_t>(frame[3]) << 8);

    // Extract signal strength - little endian
    uint16_t strength = static_cast<uint16_t>(frame[4]) |
                        (static_cast<uint16_t>(frame[5]) << 8);

    // Convert distance from cm to meters
    double dist_m = dist_cm / 100.0;

    // Create and publish Range message
    auto msg = sensor_msgs::msg::Range();
    msg.header.stamp = this->now();
    msg.header.frame_id = frame_id_;
    msg.radiation_type = sensor_msgs::msg::Range::INFRARED;
    msg.field_of_view = 0.035;  // Approximately 2 degrees
    msg.min_range = min_range_;
    msg.max_range = max_range_;
    msg.range = dist_m;

    publisher_->publish(msg);

    // Log occasionally for debugging (every 100 messages = ~1 second at 100Hz)
    msg_count_++;
    if (msg_count_ % 100 == 0) {
      RCLCPP_INFO_THROTTLE(this->get_logger(), *this->get_clock(), 1000,
                           "Range: %.3fm (%dcm), Strength: %d",
                           dist_m, dist_cm, strength);
    }
  }

  // Parameters
  std::string port_;
  int baudrate_;
  std::string frame_id_;
  double min_range_;
  double max_range_;

  // Serial port
  int serial_fd_;

  // Publisher
  rclcpp::Publisher<sensor_msgs::msg::Range>::SharedPtr publisher_;

  // Threading
  std::atomic<bool> running_;
  std::thread read_thread_;

  // Message counter
  uint64_t msg_count_;
};

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);

  try {
    auto node = std::make_shared<LunaNode>();
    rclcpp::spin(node);
  } catch (const std::exception& e) {
    RCLCPP_ERROR(rclcpp::get_logger("luna_node"), "Exception: %s", e.what());
    rclcpp::shutdown();
    return 1;
  }

  rclcpp::shutdown();
  return 0;
}
