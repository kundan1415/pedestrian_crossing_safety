"""Local settings. Override serial settings with environment variables."""
import os

HOST = "0.0.0.0"
PORT = 5000
DETECTION_THRESHOLD_CM = 10.0
SOURCE_ONLINE_SECONDS = 5.0
SERIAL_PORT = os.getenv("CROSSING_SERIAL_PORT", "").strip()
SERIAL_BAUD = 115200
SERIAL_RETRY_SECONDS = 3
