from setuptools import find_packages, setup
import os
from glob import glob

package_name = 'tf_luna_ros2'

setup(
    name=package_name,
    version='1.0.0',
    packages=find_packages(exclude=['test']),
    data_files=[
        ('share/ament_index/resource_index/packages',
            ['resource/' + package_name]),
        ('share/' + package_name, ['package.xml']),
        (os.path.join('share', package_name, 'launch'),
            glob(os.path.join('launch', '*launch.[pxy][yma]*'))),
    ],
    install_requires=['setuptools'],
    zip_safe=True,
    maintainer='Abudori',
    maintainer_email='user@example.com',
    description='ROS 2 driver for Benewake TF-Luna LiDAR sensor',
    license='Apache-2.0',
    tests_require=['pytest'],
    entry_points={
        'console_scripts': [
            'luna_node = tf_luna_ros2.luna_node:main',
        ],
    },
)
