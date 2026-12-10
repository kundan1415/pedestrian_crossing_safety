"use strict";

const modeButtons = [...document.querySelectorAll(".mode-button")];
let currentMode = "wifi";
let requestInProgress = false;

async function setMode(mode) {
  modeButtons.forEach((button) => {
    const active = button.dataset.mode === mode;
    button.classList.toggle("active", active);
    button.setAttribute("aria-pressed", String(active));
  });
  currentMode = mode;
  document.getElementById("mode-name").textContent = mode === "wifi" ? "WI-FI" : "USB";
  document.getElementById("source-label").textContent = mode === "wifi" ? "Wi-Fi" : "USB Serial";
  document.getElementById("source-help").textContent = mode === "wifi" ? "ESP8266 HTTP updates" : "ESP8266 USB serial updates";
  try {
    const response = await fetch("/api/mode", {
      method: "POST",
      headers: {"Content-Type": "application/json"},
      body: JSON.stringify({mode})
    });
    if (!response.ok) throw new Error("Could not set dashboard mode");
    await refreshData();
  } catch (error) {
    showOffline("Dashboard could not change data source. Check that Flask is running.");
  }
}

function setIndicator(name, enabled) {
  const row = document.querySelector('[data-indicator="' + name + '"]');
  if (!row) return;
  row.classList.toggle("on", Boolean(enabled));
  row.querySelector(".indicator-state").textContent = enabled ? "ON" : "OFF";
}

function showOffline(message) {
  const banner = document.getElementById("alert-banner");
  banner.className = "alert-banner state-wait";
  document.getElementById("alert-symbol").textContent = "…";
  document.getElementById("alert-kicker").textContent = "SOURCE OFFLINE";
  document.getElementById("alert-title").textContent = "Waiting for sensor data";
  document.getElementById("alert-description").textContent = message;
  document.getElementById("distance").textContent = "—";
  document.getElementById("signal-name").textContent = "—";
  document.getElementById("pedestrian-status").textContent = "No live reading available";
  document.querySelectorAll(".lamp").forEach((lamp) => lamp.classList.remove("active"));
  ["red_led", "blue_led", "green_led", "buzzer"].forEach((key) => setIndicator(key, false));
  const dot = document.getElementById("connection-dot");
  dot.className = "pulse offline";
  document.getElementById("connection-label").textContent = "Device offline";
  const sourceState = document.getElementById("source-state");
  sourceState.className = "source-state offline";
  sourceState.textContent = "OFFLINE";
}

function paintRecord(record) {
  const banner = document.getElementById("alert-banner");
  const warning = record.signal === "WARNING" || record.distance === null;
  const stopped = record.signal === "RED" || record.pedestrian;
  const safe = record.signal === "GREEN" && !warning && !stopped;
  const state = stopped ? "stop" : safe ? "safe" : "error";
  banner.className = "alert-banner state-" + state;
  document.getElementById("alert-symbol").textContent = stopped ? "!" : safe ? "✓" : "⚠";
  document.getElementById("alert-kicker").textContent = stopped ? "PEDESTRIAN DETECTED" : safe ? "CROSSING CLEAR" : "SENSOR UNAVAILABLE";
  document.getElementById("alert-title").textContent = stopped ? "STOP — Do not cross" : safe ? "SAFE TO CROSS" : "SENSOR ERROR";
  document.getElementById("alert-description").textContent = stopped ? "Object detected within the 10 cm safety zone." : safe ? "No pedestrian detected within the configured threshold." : "No valid distance reading. Check the ultrasonic sensor.";
  document.getElementById("distance").textContent = record.distance === null ? "—" : Number(record.distance).toFixed(1);
  document.getElementById("signal-name").textContent = stopped ? "RED · STOP" : safe ? "GREEN · SAFE" : "BLUE · WARNING";
  document.getElementById("pedestrian-status").textContent = stopped ? "Pedestrian detected" : safe ? "No pedestrian detected" : "Distance reading invalid";
  document.querySelectorAll(".lamp").forEach((lamp) => lamp.classList.toggle("active", lamp.dataset.signal === record.signal));
  setIndicator("red_led", record.red_led);
  setIndicator("blue_led", record.blue_led);
  setIndicator("green_led", record.green_led);
  setIndicator("buzzer", record.buzzer);
}

async function refreshData() {
  if (requestInProgress) return;
  requestInProgress = true;
  try {
    const response = await fetch("/api/data", {cache: "no-store"});
    if (!response.ok) throw new Error("Data endpoint unavailable");
    const result = await response.json();
    currentMode = result.mode || currentMode;
    document.getElementById("mode-name").textContent = currentMode === "wifi" ? "WI-FI" : "USB";
    const online = Boolean(result.online && result.record);
    const dot = document.getElementById("connection-dot");
    dot.className = "pulse " + (online ? "online" : "offline");
    document.getElementById("connection-label").textContent = online ? "Device online" : "Device offline";
    const sourceState = document.getElementById("source-state");
    sourceState.className = "source-state " + (online ? "online" : "offline");
    sourceState.textContent = online ? "ONLINE" : "OFFLINE";
    if (!online) {
      showOffline(result.message || "No recent data from the selected source.");
      document.getElementById("last-update").textContent = result.last_record ? new Date(result.last_record.received_at).toLocaleTimeString() + " · stale" : "No data received";
    } else {
      paintRecord(result.record);
      document.getElementById("last-update").textContent = new Date(result.record.received_at).toLocaleTimeString();
    }
  } catch (error) {
    showOffline("Cannot reach the Flask server. Start app.py and reload this page.");
    document.getElementById("last-update").textContent = "Server unavailable";
  } finally {
    requestInProgress = false;
  }
}

modeButtons.forEach((button) => button.addEventListener("click", () => setMode(button.dataset.mode)));
setMode("wifi");
window.setInterval(refreshData, 1000);
