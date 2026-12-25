const BLYNK_API = "https://sgp1.blynk.cloud/external/api";
const READ_INTERVAL_MS = 5000;

function getPairingToken() {
  return window.localStorage.getItem("token");
}

function setMessage(message) {
  const messageElement = document.getElementById("msg");
  if (messageElement) {
    messageElement.textContent = message;
  }
}

function setOnlineState(isOnline) {
  const onlineElement = document.getElementById("online");
  if (onlineElement) {
    onlineElement.textContent = isOnline
      ? "Pill box is online"
      : "Pill box is offline";
  }
}

function normalizeResponse(value) {
  if (Array.isArray(value)) {
    return value.length ? normalizeResponse(value[0]) : "";
  }

  if (value && typeof value === "object") {
    if (Object.prototype.hasOwnProperty.call(value, "value")) {
      return normalizeResponse(value.value);
    }
    if (Object.prototype.hasOwnProperty.call(value, "data")) {
      return normalizeResponse(value.data);
    }
  }

  if (value === null || value === undefined) {
    return "";
  }

  return String(value);
}

async function readBlynkEndpoint(path, token) {
  const url =
    BLYNK_API +
    path +
    (path.includes("?") ? "&" : "?") +
    "token=" +
    encodeURIComponent(token);

  const response = await fetch(url, {
    method: "GET",
    cache: "no-store",
  });

  if (!response.ok) {
    throw new Error("Blynk request failed");
  }

  const text = await response.text();

  if (!text) {
    return "";
  }

  try {
    return JSON.parse(text);
  } catch (error) {
    return text;
  }
}

async function readPin(pin, token) {
  const value = await readBlynkEndpoint("/get?" + encodeURIComponent(pin), token);
  return normalizeResponse(value);
}

async function pollBlynk() {
  const token = getPairingToken();

  if (!token) {
    setOnlineState(false);
    setMessage("No pill box token. Scan a QR code or enter the code manually.");

    const statusElement = document.getElementById("status");
    const lastElement = document.getElementById("last");
    const alertElement = document.getElementById("alert");
    if (statusElement) statusElement.textContent = "Waiting for pill box";
    if (lastElement) lastElement.textContent = "No last event";
    if (alertElement) alertElement.textContent = "";
    return;
  }

  try {
    const [connectedValue, status, lastEvent, alert] = await Promise.all([
      readBlynkEndpoint("/isHardwareConnected", token),
      readPin("V1", token),
      readPin("V2", token),
      readPin("V6", token),
    ]);

    const connectedText = normalizeResponse(connectedValue).trim().toLowerCase();
    const isConnected =
      connectedText === "true" ||
      connectedText === "1";

    setOnlineState(isConnected);

    const statusElement = document.getElementById("status");
    const lastElement = document.getElementById("last");
    const alertElement = document.getElementById("alert");

    if (statusElement) {
      statusElement.textContent = status || "No status";
    }
    if (lastElement) {
      lastElement.textContent = lastEvent || "No last event";
    }
    if (alertElement) {
      alertElement.textContent = alert || "";
    }

    setMessage(isConnected ? "" : "Pill box is offline.");
  } catch (error) {
    setOnlineState(false);

    const statusElement = document.getElementById("status");
    const lastElement = document.getElementById("last");
    const alertElement = document.getElementById("alert");

    if (statusElement) statusElement.textContent = "Status unavailable";
    if (lastElement) lastElement.textContent = "Last event unavailable";
    if (alertElement) alertElement.textContent = "";

    setMessage("Unable to reach the pill box. Check the token or internet connection.");
  }
}

async function writeCommand(command) {
  const token = getPairingToken();

  if (!token) {
    setMessage("No pill box token. Scan a QR code or enter the code manually.");
    return;
  }

  try {
    await readBlynkEndpoint("/update?V3=" + encodeURIComponent(command), token);
    setMessage("");
  } catch (error) {
    setMessage("Request failed. Unable to send the pill box command.");
  }
}

document.querySelectorAll("[data-cmd]").forEach((button) => {
  button.addEventListener("click", () => {
    writeCommand(button.getAttribute("data-cmd"));
  });
});

pollBlynk();
window.setInterval(pollBlynk, READ_INTERVAL_MS);