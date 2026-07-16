const assets = require("./config_page.generated");
const oauth = require("./oauth");

function closeUrl(value) {
    return "pebblejs://close#" + encodeURIComponent(JSON.stringify(value));
}

function replace(source, token, value) {
    return source.split(token).join(value);
}

function escapeHtml(value) {
    return String(value || "")
        .replace(/&/g, "&amp;")
        .replace(/</g, "&lt;")
        .replace(/>/g, "&gt;")
        .replace(/"/g, "&quot;")
        .replace(/'/g, "&#39;");
}

function scriptJson(value) {
    return JSON.stringify(value).replace(/</g, "\\u003c");
}

function dataUrl(html) {
    return "data:text/html;charset=utf-8," + encodeURIComponent(html);
}

function page(auth, state) {
    const pageData = {
        authorizeUrl: oauth.authorizeUrl(state),
        connected: auth.status === "ready",
        reconnect: auth.status === "expired" || auth.status === "rejected",
        showDisconnect: Boolean(auth.accessToken),
        disconnectUrl: closeUrl({ action: "disconnect" })
    };
    let html = replace(assets.PAGE_HTML, "%%STYLES%%", assets.PAGE_CSS);
    html = replace(html, "%%PAGE_DATA%%", scriptJson(pageData));
    html = replace(html, "%%CLIENT_SCRIPT%%", assets.PAGE_JS);
    return dataUrl(html);
}

function errorPage(message) {
    let html = replace(assets.ERROR_HTML, "%%STYLES%%", assets.PAGE_CSS);
    html = replace(html, "%%MESSAGE%%",
                   escapeHtml(message || "Secure authorization is unavailable."));
    return dataUrl(html);
}

module.exports = { closeUrl, errorPage, page };
