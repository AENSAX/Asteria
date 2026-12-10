"use strict";

const toggle = document.querySelector("#source-toggle");
const pageUrl = document.querySelector("#page-url");
const feedback = document.querySelector(".feedback");
const feedbackText = document.querySelector("#feedback-text");
const retry = document.querySelector("#retry");
let enabled = false;
let ready = false;
let saving = false;
let settingsRevision = 0;

function render() {
    toggle.disabled = !ready || saving;
    toggle.textContent = saving ? "保存中" : !ready ? "读取中" : enabled ? "已启用" : "已停用";
    toggle.setAttribute("aria-pressed", String(enabled));
    toggle.setAttribute("aria-busy", String(saving));
}

function report(message) {
    feedbackText.textContent = message;
    feedback.hidden = !message;
}

async function loadSettings() {
    const revision = settingsRevision;
    report("");
    try {
        const settings = await chrome.storage.local.get({attachPageSource: true});
        if (revision !== settingsRevision) return;
        enabled = settings.attachPageSource === true;
        ready = true;
    } catch {
        if (revision === settingsRevision) { ready = false; report("无法读取设置"); }
    } finally { render(); }
}

async function toggleSource() {
    if (!ready || saving) return;
    const next = !enabled;
    const revision = settingsRevision;
    saving = true;
    report("");
    render();
    try {
        await chrome.storage.local.set({attachPageSource: next});
        if (revision === settingsRevision) enabled = next;
    } catch { report("设置保存失败"); }
    finally { saving = false; render(); }
}

async function loadPage() {
    try {
        const [tab] = await chrome.tabs.query({active: true, currentWindow: true});
        const url = new URL(tab?.url ?? "");
        if (url.protocol !== "http:" && url.protocol !== "https:") throw new Error("Unsupported page");
        pageUrl.textContent = url.href;
        pageUrl.classList.remove("unavailable");
    } catch {
        pageUrl.textContent = "此页面不支持网页拖入";
        pageUrl.classList.add("unavailable");
    }
}

chrome.storage.onChanged.addListener((changes, area) => {
    if (area !== "local" || !Object.hasOwn(changes, "attachPageSource")) return;
    settingsRevision++;
    const value = changes.attachPageSource.newValue;
    enabled = value === undefined || value === true;
    ready = true;
    render();
});
toggle.addEventListener("click", toggleSource);
retry.addEventListener("click", loadSettings);
loadSettings();
loadPage();
