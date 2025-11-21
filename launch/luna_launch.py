from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    return LaunchDescription([
        # Declare launch arguments
        DeclareLaunchArgument(
            'port',
            default_value='/dev/ttyUSB0',
            description='Serial port for TF-Luna sensor'
        ),
        DeclareLaunchArgument(
            'baudrate',
            default_value='115200',
            description='Baud rate for serial communication'
        ),
        DeclareLaunchArgument(
            'frame_id',
            default_value='tf_luna_link',
            description='Frame ID for the sensor data'
        ),
        DeclareLaunchArgument(
            'min_range',
            default_value='0.2',
            description='Minimum range in meters'
        ),
        DeclareLaunchArgument(
            'max_range',
            default_value='8.0',
            description='Maximum range in meters'
        ),

        # Launch the luna_node
        Node(
            package='tf_luna_ros2',
            executable='luna_node',
            name='luna_node',
            output='screen',
            parameters=[{
                'port': LaunchConfiguration('port'),
                'baudrate': LaunchConfiguration('baudrate'),
                'frame_id': LaunchConfiguration('frame_id'),
                'min_range': LaunchConfiguration('min_range'),
                'max_range': LaunchConfiguration('max_range'),
            }]
        )
    ])
