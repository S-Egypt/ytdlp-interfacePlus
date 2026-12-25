// Popup: reads the current tab's URL and video time, then sends one request to the native host.
const HOST = "com.ytdlp_interface.host";
const $ = (id) => document.getElementById(id);
let currentUrl = "";
let videoTime = null;

function setStatus(text, cls) {
  const el = $("status");
  el.textContent = text;
  el.className = cls || "";
}

function isVideoUrl(url) {
  return /^https:\/\/(www\.youtube\.com\/watch|youtu\.be\/|www\.youtube\.com\/shorts\/)/.test(url);
}

function formatTime(seconds) {
  const s = Math.floor(seconds);
  const h = Math.floor(s / 3600), m = Math.floor((s % 3600) / 60), sec = s % 60;
  const pad = (n) => String(n).padStart(2, "0");
  return h ? `${h}:${pad(m)}:${pad(sec)}` : `${m}:${pad(sec)}`;
}

async function readPage() {
  const [tab] = await chrome.tabs.query({ active: true, currentWindow: true });
  currentUrl = tab && tab.url ? tab.url : "";
  $("url").textContent = currentUrl || "No page";
  if (!tab || !isVideoUrl(currentUrl)) {
    setStatus("Open a YouTube video to send it.", "err");
    $("send").disabled = true;
    return;
  }
  try {
    const [res] = await chrome.scripting.executeScript({
      target: { tabId: tab.id },
      func: () => {
        const v = document.querySelector("video");
        return v && isFinite(v.currentTime) ? v.currentTime : null;
      },
    });
    videoTime = res && res.result !== undefined ? res.result : null;
  } catch (e) {
    videoTime = null;
  }
}

function sectionsFromForm() {
  if ($("whole").checked) return [];
  const start = $("start").value.trim() || "0";
  const end = $("end").value.trim() || "end";
  return [{ start, end }];
}

function send(message) {
  return new Promise((resolve) => {
    chrome.runtime.sendNativeMessage(HOST, message, (response) => {
      if (chrome.runtime.lastError) {
        resolve({ ok: false, error: chrome.runtime.lastError.message });
      } else {
        resolve(response || { ok: false, error: "no response" });
      }
    });
  });
}

$("fromNow").addEventListener("click", () => {
  if (videoTime !== null) $("start").value = formatTime(videoTime);
});
$("endNow").addEventListener("click", () => {
  if (videoTime !== null) $("end").value = formatTime(videoTime);
});
$("whole").addEventListener("change", () => {
  $("range").style.display = $("whole").checked ? "none" : "block";
});

$("ping").addEventListener("click", async () => {
  const r = await send({ type: "ping" });
  setStatus(r.ok ? "App connected." : "Not connected: " + r.error, r.ok ? "ok" : "err");
});

$("send").addEventListener("click", async () => {
  const sections = sectionsFromForm();
  const r = await send({ type: "add", url: currentUrl, sections, source: "chrome" });
  if (r.ok) {
    setStatus("Sent. It will appear in the app's queue within a few seconds.", "ok");
  } else {
    setStatus("Failed: " + r.error, "err");
  }
});

readPage();
