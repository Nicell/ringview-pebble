(function () {
  "use strict";

  var settings = window.RINGVIEW_SETTINGS;
  var status = document.getElementById("connection-status");
  var connect = document.getElementById("connect");
  var disconnect = document.getElementById("disconnect");
  var disconnectSection = document.getElementById("disconnect-section");

  if (settings.connected) {
    status.textContent = "Connected";
    status.className = "status-value ok";
    connect.textContent = "Reconnect";
  } else if (settings.reconnect) {
    status.textContent = "Reconnect required";
    status.className = "status-value warn";
    connect.textContent = "Reconnect";
  }

  if (settings.showDisconnect) disconnectSection.hidden = false;

  connect.onclick = function () {
    connect.disabled = true;
    connect.className += " loading";
    connect.textContent = "Opening authorization…";
    setTimeout(function () {
      window.location.href = settings.authorizeUrl;
    }, 50);
  };

  disconnect.onclick = function () {
    window.location.href = settings.disconnectUrl;
  };
}());
