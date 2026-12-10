// KWin 6 Wayland Helper Script for KPop
// Exposes global cursor coordinates and active window resourceClass over D-Bus
// without requiring X11 pointer grabs.

function pushContext(win) {
  const pos = workspace.cursorPos;
  const active = win || workspace.activeWindow;
  const resourceClass = active ? String(active.resourceClass || "") : "";

  callDBus(
    "org.kde.kpop",
    "/KPop",
    "org.kde.kpop.Daemon",
    "updatePointerContext",
    Math.round(pos.x),
    Math.round(pos.y),
    resourceClass
  );
}

workspace.windowActivated.connect(function (win) {
  pushContext(win);
});

workspace.cursorPosChanged.connect(function () {
  pushContext(workspace.activeWindow);
});

pushContext(workspace.activeWindow);
