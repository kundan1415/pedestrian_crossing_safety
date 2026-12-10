"""Flask backend for the ESP8266 pedestrian crossing prototype."""
from __future__ import annotations

import logging
import threading
import time
from datetime import datetime, timezone
from typing import Any

from flask import Flask, jsonify, render_template, request
from serial import Serial, SerialException
from serial.tools import list_ports

import config

app = Flask(__name__)
logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
logger = logging.getLogger("crossing")

_lock = threading.RLock()
_selected_mode = "wifi"
_latest: dict[str, dict[str, Any] | None] = {"wifi": None, "usb": None}
_serial_thread_started = False


def utc_now() -> datetime:
    return datetime.now(timezone.utc)


def normalize_payload(payload: Any) -> dict[str, Any] | None:
    """Validate and normalize a sensor record shared by firmware and dashboard."""
    if not isinstance(payload, dict):
        return None
    raw_distance = payload.get("distance")
    distance: float | None = None
    if raw_distance is not None:
        if isinstance(raw_distance, bool) or not isinstance(raw_distance, (int, float)):
            return None
        distance = float(raw_distance)
        if distance < 0 or distance > 500:
            return None
    pedestrian = payload.get("pedestrian")
    buzzer = payload.get("buzzer")
    signal = payload.get("signal")
    if not isinstance(pedestrian, bool) or not isinstance(buzzer, bool):
        return None
    if signal not in {"RED", "GREEN", "WARNING"}:
        return None
    red_led = payload.get("red_led", signal == "RED")
    blue_led = payload.get("blue_led", signal == "WARNING")
    green_led = payload.get("green_led", signal == "GREEN")
    if not all(isinstance(value, bool) for value in (red_led, blue_led, green_led)):
        return None
    if distance is None:
        # Invalid sensor readings are explicitly warning, never silently safe.
        if signal != "WARNING" or pedestrian or buzzer or red_led or green_led or not blue_led:
            return None
    else:
        expected_stop = distance <= config.DETECTION_THRESHOLD_CM
        expected_signal = "RED" if expected_stop else "GREEN"
        if pedestrian != expected_stop or signal != expected_signal:
            return None
        if red_led != expected_stop or buzzer != expected_stop or blue_led or green_led == expected_stop:
            return None
    return {
        "distance": distance,
        "pedestrian": pedestrian,
        "signal": signal,
        "buzzer": buzzer,
        "red_led": red_led,
        "blue_led": blue_led,
        "green_led": green_led,
    }


def save_record(source: str, payload: Any) -> bool:
    record = normalize_payload(payload)
    if record is None:
        return False
    record["received_at"] = utc_now().isoformat()
    record["source"] = source
    with _lock:
        _latest[source] = record
    return True


def source_snapshot(source: str) -> dict[str, Any] | None:
    with _lock:
        record = dict(_latest[source]) if _latest[source] else None
    if record is None:
        return None
    try:
        received = datetime.fromisoformat(record["received_at"])
        age = max(0.0, (utc_now() - received).total_seconds())
    except (ValueError, TypeError, KeyError):
        age = float("inf")
    record["age_seconds"] = age
    record["online"] = age <= config.SOURCE_ONLINE_SECONDS
    return record


@app.get("/")
def dashboard():
    return render_template("index.html", threshold=config.DETECTION_THRESHOLD_CM)


@app.post("/api/data")
def receive_wifi_data():
    payload = request.get_json(silent=True)
    if not save_record("wifi", payload):
        return jsonify({"ok": False, "error": "Invalid sensor JSON or fields"}), 400
    return jsonify({"ok": True})


@app.post("/api/mode")
def select_mode():
    global _selected_mode
    payload = request.get_json(silent=True) or {}
    mode = payload.get("mode")
    if mode not in {"wifi", "usb"}:
        return jsonify({"ok": False, "error": "mode must be wifi or usb"}), 400
    with _lock:
        _selected_mode = mode
    return jsonify({"ok": True, "mode": mode})


@app.get("/api/data")
def selected_data():
    with _lock:
        mode = _selected_mode
    record = source_snapshot(mode)
    online = bool(record and record["online"])
    return jsonify({
        "mode": mode,
        "source": mode,
        "online": online,
        "record": record if online else None,
        "last_record": record,
        "threshold_cm": config.DETECTION_THRESHOLD_CM,
        "message": None if online else f"No recent {mode.upper()} data. Check the device and selected source.",
    })


@app.get("/api/ports")
def serial_ports():
    return jsonify({
        "ports": [
            {"device": port.device, "description": port.description, "manufacturer": port.manufacturer}
            for port in list_ports.comports()
        ],
        "configured_port": config.SERIAL_PORT or None,
    })


def serial_reader() -> None:
    """Keep reading newline-delimited JSON without blocking Flask requests."""
    while True:
        if not config.SERIAL_PORT:
            time.sleep(2)
            continue
        try:
            logger.info("Opening USB serial port %s at %s baud", config.SERIAL_PORT, config.SERIAL_BAUD)
            with Serial(config.SERIAL_PORT, config.SERIAL_BAUD, timeout=1) as connection:
                while True:
                    line = connection.readline()
                    if not line:
                        continue
                    try:
                        text = line.decode("utf-8", errors="strict").strip()
                        import json
                        payload = json.loads(text)
                    except (UnicodeDecodeError, ValueError):
                        logger.warning("Ignoring malformed serial JSON line")
                        continue
                    if not save_record("usb", payload):
                        logger.warning("Ignoring serial record with missing or invalid fields")
        except (SerialException, OSError) as exc:
            logger.warning("USB serial unavailable (%s); retrying in %s seconds", exc, config.SERIAL_RETRY_SECONDS)
            time.sleep(config.SERIAL_RETRY_SECONDS)


def start_serial_reader() -> None:
    global _serial_thread_started
    with _lock:
        if _serial_thread_started:
            return
        _serial_thread_started = True
    threading.Thread(target=serial_reader, name="usb-serial-reader", daemon=True).start()


@app.get("/api/health")
def health():
    with _lock:
        mode = _selected_mode
    record = source_snapshot(mode)
    return jsonify({"ok": True, "mode": mode, "selected_source_online": bool(record and record["online"])})


if __name__ == "__main__":
    start_serial_reader()
    app.run(host=config.HOST, port=config.PORT, debug=False, threaded=True)
