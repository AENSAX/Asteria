(() => {
    "use strict";

    let enabled = false;
    let settingsRevision = 0;
    chrome.storage.onChanged.addListener((changes, area) => {
        if (area !== "local" || !Object.hasOwn(changes, "attachPageSource")) return;
        settingsRevision++;
        const value = changes.attachPageSource.newValue;
        enabled = value === undefined || value === true;
    });
    const initialRevision = settingsRevision;
    chrome.storage.local.get({attachPageSource: true}).then(settings => {
        if (settingsRevision === initialRevision) enabled = settings.attachPageSource === true;
    }).catch(() => { /* A failed settings read leaves the feature disabled. */ });

    const previousMarker = /<!--asteria-page-source:v1:[A-Za-z0-9+/=]+-->/g;
    const escapeAttribute = value => value.replace(/[&"<>]/g, character =>
        ({ "&": "&amp;", '"': "&quot;", "<": "&lt;", ">": "&gt;" })[character]);

    function attachPageSource(event) {
        try {
            if (!enabled || !chrome.runtime.id || !event.dataTransfer || event.defaultPrevented) return;
            let html = event.dataTransfer.getData("text/html");
            if (!/<img\b/i.test(html)) {
                const image = event.composedPath().find(node => node?.nodeType === 1 && node.localName === "img");
                if (!image) return;
                const resource = new URL(image.currentSrc || image.src, document.baseURI);
                if (resource.protocol !== "http:" && resource.protocol !== "https:") return;
                html = `<img src="${escapeAttribute(resource.href)}">`;
            }
            let page = window.location.href;
            try { page = window.top.location.href; } catch { /* Cross-origin frame: use its own document URL. */ }
            if (page.length > 16384 || !/^https?:\/\//i.test(page)) return;
            const encoded = btoa(String.fromCharCode(...new TextEncoder().encode(page)));
            // An invisible HTML comment survives native drag transport without custom MIME converters.
            event.dataTransfer.setData("text/html",
                `<!--asteria-page-source:v1:${encoded}-->${html.replace(previousMarker, "")}`);
        } catch {
            // Leave the browser's normal drag data intact if the site disallows access.
        }
    }

    // Capture handles sites that stop bubbling; the final pass preserves later site changes.
    window.addEventListener("dragstart", attachPageSource, true);
    window.addEventListener("dragstart", attachPageSource);
})();
