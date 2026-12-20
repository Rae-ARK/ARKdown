// All Markdown→HTML rendering happens in the C++ core (core/src/markdown_render.cpp),
// reached via the `render_markdown` Tauri command. This file does no parsing of its
// own — it is glue: platform detection, file selection, and DOM injection only.

const { invoke } = window.__TAURI__.core;
const { listen } = window.__TAURI__.event;
const { open } = window.__TAURI__.dialog;

const appEl = document.getElementById("app");
const platformStylesheet = document.getElementById("platform-stylesheet");
const docContainer = document.getElementById("doc-container");
const docTitle = document.getElementById("doc-title");
const openBtn = document.getElementById("open-btn");
const fileInput = document.getElementById("file-input");

async function applyPlatformStylesheet() {
  try {
    const info = await invoke("get_platform_info");
    appEl.dataset.platform = info.os;
    platformStylesheet.href = info.isMobile ? "styles/material.css" : "styles/tenfoot.css";
  } catch (err) {
    // Running outside Tauri (e.g. a plain browser preview during
    // frontend-only iteration) — fall back to the mobile stylesheet
    // rather than leaving the page unstyled.
    console.warn("get_platform_info unavailable, defaulting to material.css:", err);
    platformStylesheet.href = "styles/material.css";
  }
}

async function renderAndDisplay(markdownSource, title) {
  docTitle.textContent = title ?? "ARKdown";
  try {
    const response = await invoke("render_markdown", { source: markdownSource });
    docContainer.innerHTML = response.html;
    docContainer.focus();
  } catch (err) {
    docContainer.innerHTML = `<p class="empty-state">Couldn't render this file: ${escapeHtml(String(err))}</p>`;
  }
}

function escapeHtml(s) {
  return s.replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]));
}

// --- Manual "Open" button: the in-app file picker ---
openBtn.addEventListener("click", async () => {
  try {
    const selected = await open({
      multiple: false,
      filters: [{ name: "Markdown", extensions: ["md", "markdown", "mkd"] }],
    });
    if (!selected) return;
    const text = await invoke("read_opened_document", { path: selected, uri: selected });
    const name = selected.split(/[\\/]/).pop();
    await renderAndDisplay(text, name);
  } catch (err) {
    console.error("Open failed:", err);
  }
});

// --- OS-level "default app for .md" launches ---
// Fired by lib.rs's RunEvent::Opened handler, for both a cold start (app
// wasn't running yet) and a live open (user picked another .md file while
// ARKdown was already open). `url` is a content:// URI on Android (SAF
// grant) or a file:// path everywhere else — read_opened_document in
// commands.rs branches on platform, not on this file's logic.
listen("arkdown://opened", async (event) => {
  const url = event.payload;
  try {
    const text = await invoke("read_opened_document", { path: url, uri: url });
    const name = decodeURIComponent(url.split(/[\\/]/).pop() ?? url);
    await renderAndDisplay(text, name);
  } catch (err) {
    console.error("Failed to open launched document:", err);
  }
});

applyPlatformStylesheet();
