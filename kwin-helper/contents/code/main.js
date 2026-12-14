// KWin 6 Wayland Helper Script for KPop
// Exposes throttled cursor coordinates, active window resourceClass, and
// KWin-side cursor shake detection over D-Bus without X11 pointer grabs.

var shakeEnabled = false;
var requiredReversals = 4;
var windowMs = 450;
var minDistancePx = 28;
var cooldownMs = 800;

var lastX = -1;
var lastY = -1;
var lastDirX = 0;
var lastDirY = 0;
var legDistanceX = 0;
var legDistanceY = 0;
var reversalTimestamps = [];
var lastTriggerMs = 0;
var lastCursorSyncMs = 0;
var cursorFlushTimer = null;

try {
  cursorFlushTimer = new QTimer();
  cursorFlushTimer.singleShot = true;
  cursorFlushTimer.interval = 35;
  cursorFlushTimer.timeout.connect(function () {
    lastCursorSyncMs = Date.now();
    pushContext(workspace.activeWindow);
  });
} catch (e) {
  cursorFlushTimer = null;
}

function readBoolConfig(key, fallback) {
  var val = readConfig(key, fallback);
  if (typeof val === "boolean") {
    return val;
  }
  if (typeof val === "string") {
    return val.toLowerCase() === "true" || val === "1";
  }
  return Boolean(val);
}

function readIntConfig(key, fallback) {
  var val = parseInt(readConfig(key, fallback), 10);
  return isFinite(val) ? val : fallback;
}

function reloadSettings() {
  shakeEnabled = readBoolConfig("shakeEnabled", false);
  requiredReversals = readIntConfig("reversals", 4);
  windowMs = readIntConfig("windowMs", 450);
  minDistancePx = readIntConfig("minDistancePx", 28);
  cooldownMs = readIntConfig("cooldownMs", 800);
}

function activeResourceClass(win) {
  var active = win || workspace.activeWindow;
  return active ? String(active.resourceClass || "") : "";
}

function pushContext(win) {
  var pos = workspace.cursorPos;
  callDBus(
    "org.kde.kpop",
    "/KPop",
    "org.kde.kpop.Daemon",
    "updatePointerContext",
    Math.round(pos.x),
    Math.round(pos.y),
    activeResourceClass(win)
  );
}

function recordReversal(now, pos) {
  reversalTimestamps.push(now);
  var cutoff = now - windowMs;
  var kept = [];
  for (var i = 0; i < reversalTimestamps.length; ++i) {
    if (reversalTimestamps[i] >= cutoff) {
      kept.push(reversalTimestamps[i]);
    }
  }
  reversalTimestamps = kept;

  if (reversalTimestamps.length >= requiredReversals && (now - lastTriggerMs) >= cooldownMs) {
    lastTriggerMs = now;
    reversalTimestamps = [];
    lastDirX = 0;
    lastDirY = 0;
    legDistanceX = 0;
    legDistanceY = 0;
    callDBus(
      "org.kde.kpop",
      "/KPop",
      "org.kde.kpop.Daemon",
      "triggerFromShake",
      Math.round(pos.x),
      Math.round(pos.y),
      activeResourceClass(null)
    );
  }
}

function onCursorPosChanged() {
  var pos = workspace.cursorPos;
  var now = Date.now();

  if ((now - lastCursorSyncMs) >= 25) {
    lastCursorSyncMs = now;
    pushContext(workspace.activeWindow);
    if (cursorFlushTimer) {
      cursorFlushTimer.stop();
    }
  } else if (cursorFlushTimer) {
    cursorFlushTimer.start();
  }

  if (!shakeEnabled) {
    return;
  }

  if (lastX < 0) {
    lastX = pos.x;
    lastY = pos.y;
    return;
  }

  var dx = pos.x - lastX;
  var dy = pos.y - lastY;
  lastX = pos.x;
  lastY = pos.y;

  if (Math.abs(dx) >= 2) {
    var dirX = dx > 0 ? 1 : -1;
    if (lastDirX === 0 || dirX === lastDirX) {
      legDistanceX += Math.abs(dx);
      lastDirX = dirX;
    } else {
      if (legDistanceX >= minDistancePx) {
        recordReversal(now, pos);
      }
      lastDirX = dirX;
      legDistanceX = Math.abs(dx);
    }
  }

  if (Math.abs(dy) >= 2) {
    var dirY = dy > 0 ? 1 : -1;
    if (lastDirY === 0 || dirY === lastDirY) {
      legDistanceY += Math.abs(dy);
      lastDirY = dirY;
    } else {
      if (legDistanceY >= minDistancePx) {
        recordReversal(now, pos);
      }
      lastDirY = dirY;
      legDistanceY = Math.abs(dy);
    }
  }
}

reloadSettings();
options.configChanged.connect(reloadSettings);
workspace.windowActivated.connect(function (win) {
  pushContext(win);
});
workspace.cursorPosChanged.connect(onCursorPosChanged);

pushContext(workspace.activeWindow);
