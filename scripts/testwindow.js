// KWin script: windows of test runs (title "OpenGothic-Test", see OG_TEST_WINDOW) go to the last virtual desktop.
// Load:   qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript $PWD/scripts/testwindow.js ogtest
//         qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.start
// Unload: qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.unloadScript ogtest
// Nothing is stored in the settings of KDE; the script is gone after the next login.
function move(w) {
  if (!w.caption || w.caption.indexOf("OpenGothic-Test") !== 0)
    return;
  const all = workspace.desktops;
  const last = all[all.length - 1];
  if (w.desktops.length !== 1 || w.desktops[0] !== last) {
    const before = workspace.activeWindow;
    w.desktops = [last];
    // the user keeps typing where they were
    if (before === w) {
      const others = workspace.stackingOrder.filter(o => o !== w && o.normalWindow && !o.minimized &&
          (o.desktops.length === 0 || o.desktops.indexOf(workspace.currentDesktop) >= 0));
      if (others.length > 0)
        workspace.activeWindow = others[others.length - 1];
    }
  }
}
function watch(w) {
  move(w);
  w.captionChanged.connect(() => move(w));
}
workspace.windowList().forEach(watch);
workspace.windowAdded.connect(watch);
