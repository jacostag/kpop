#include <cstdio>

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QTemporaryDir>

#include "ActionRunner.h"
#include "ConfigManager.h"
#include "EiKeyInjector.h"
#include "SelectionMonitor.h"
#include "TintedIconProvider.h"
#include "TrayController.h"
#include "UpdateChecker.h"

int main(int argc, char *argv[])
{
  QApplication app(argc, argv);
  app.setApplicationName(QStringLiteral("kpop"));
  app.setApplicationDisplayName(QStringLiteral("KPop"));
  app.setApplicationVersion(QStringLiteral(KPOP_VERSION));
  app.setOrganizationDomain(QStringLiteral("kde.org"));
  app.setDesktopFileName(QStringLiteral("org.kde.kpop"));
  app.setQuitOnLastWindowClosed(false);

  if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
    QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
  }

  auto fail = [](const char *msg) {
    std::fprintf(stderr, "kpop smoke-test FAILED: %s\n", msg);
    return 1;
  };

  QTemporaryDir tmpDir;
  if (!tmpDir.isValid()) {
    return fail("Could not create temporary config directory");
  }
  qputenv("XDG_CONFIG_HOME", tmpDir.path().toUtf8());

  ConfigManager configManager(false);
  const QString testCfg = qEnvironmentVariable("KPOP_TEST_CONFIG");
  if (!testCfg.isEmpty() && QFile::exists(testCfg)) {
    if (!configManager.loadFromFile(testCfg)) {
      return fail("ConfigManager::loadFromFile failed");
    }
  }
  if (configManager.extensions().isEmpty()) {
    return fail("No extensions loaded");
  }

  // Test XDG autostart enable/disable
  const QString autostartPath = tmpDir.path() + QStringLiteral("/autostart/org.kde.kpop.desktop");
  if (!configManager.setAutostartEnabled(true)
      || !configManager.autostartEnabled()
      || !QFile::exists(autostartPath)) {
    return fail("setAutostartEnabled(true) failed");
  }
  configManager.refreshAutostartState();
  if (!configManager.autostartEnabled()) {
    return fail("refreshAutostartState did not detect autostart desktop file");
  }
  if (!configManager.setAutostartEnabled(false)
      || configManager.autostartEnabled()
      || QFile::exists(autostartPath)) {
    return fail("setAutostartEnabled(false) failed");
  }

  // Test GitHub release version comparator
  if (!UpdateChecker::isNewerVersion(QStringLiteral("v0.1.5"), QStringLiteral("0.1.4"))
      || !UpdateChecker::isNewerVersion(QStringLiteral("v0.2.0"), QStringLiteral("0.1.9"))
      || !UpdateChecker::isNewerVersion(QStringLiteral("1.0.0"), QStringLiteral("0.9.9"))
      || UpdateChecker::isNewerVersion(QStringLiteral("v0.1.4"), QStringLiteral("0.1.4"))
      || UpdateChecker::isNewerVersion(QStringLiteral("v0.1.3"), QStringLiteral("0.1.4"))) {
    return fail("UpdateChecker::isNewerVersion mismatch");
  }

  // Test per-file custom action CRUD
  if (!configManager.addCustomAction(
        QStringLiteral("Smoke Test Action"),
        QStringLiteral("Smoke"),
        QStringLiteral("shell"),
        QStringLiteral("echo ok"),
        QString(),
        QStringLiteral("copy"),
        false)) {
    return fail("addCustomAction failed");
  }
  const QString smokeActionPath = configManager.customActionsDir()
    + QStringLiteral("/custom-smoke-test-action.json");
  if (!QFile::exists(smokeActionPath)) {
    return fail("addCustomAction did not create per-file JSON");
  }
  if (!configManager.updateCustomAction(
        QStringLiteral("custom-smoke-test-action"),
        QStringLiteral("Smoke Updated"),
        QStringLiteral("Smoke2"),
        QStringLiteral("url"),
        QStringLiteral("https://example.org/?q={{QUERY}}"),
        QStringLiteral("^test$"),
        QStringLiteral("open"),
        true)) {
    return fail("updateCustomAction failed");
  }
  if (!QFile::exists(smokeActionPath)) {
    return fail("updateCustomAction lost per-file JSON");
  }
  if (!configManager.removeCustomAction(QStringLiteral("custom-smoke-test-action"))) {
    return fail("removeCustomAction failed");
  }
  if (QFile::exists(smokeActionPath)) {
    return fail("removeCustomAction did not delete per-file JSON");
  }

  // Test v3 -> v4 inline custom action migration into per-file actions/
  {
    QTemporaryDir migrateTmp;
    if (!migrateTmp.isValid()) {
      return fail("Could not create migration temp dir");
    }
    qputenv("XDG_CONFIG_HOME", migrateTmp.path().toUtf8());
    const QString kpopDir = migrateTmp.path() + QStringLiteral("/kpop");
    QDir().mkpath(kpopDir);
    QFile v3File(kpopDir + QStringLiteral("/extensions.json"));
    if (!v3File.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
      return fail("Could not write v3 migration fixture");
    }
    v3File.write(
      "{\"schemaVersion\":3,\"actions\":["
      "{\"id\":\"core-copy\",\"name\":\"Copy\",\"shortLabel\":\"Copy\",\"category\":\"core\","
      "\"enabled\":true,\"iconOnly\":true,\"iconKey\":\"copy\",\"executionKind\":\"clipboard_copy\","
      "\"payload\":\"\",\"outputBehavior\":\"copy\"},"
      "{\"id\":\"custom-legacy-test\",\"name\":\"Legacy Test\",\"shortLabel\":\"Legacy\","
      "\"category\":\"custom\",\"enabled\":true,\"iconKey\":\"command\",\"executionKind\":\"shell\","
      "\"payload\":\"echo hi\",\"outputBehavior\":\"copy\"}"
      "]}"
    );
    v3File.close();

    ConfigManager migratedMgr(false);
    const QString migratedPath = migratedMgr.customActionsDir() + QStringLiteral("/custom-legacy-test.json");
    if (!QFile::exists(migratedPath)) {
      return fail("v3 -> v4 migration did not create custom-legacy-test.json");
    }
    qputenv("XDG_CONFIG_HOME", tmpDir.path().toUtf8());
  }

  // Test built-in transforms
  if (ActionRunner::runBuiltinTransform(QStringLiteral("uppercase"), QStringLiteral("kpop")) != QStringLiteral("KPOP")) {
    return fail("uppercase transform mismatch");
  }
  if (ActionRunner::runBuiltinTransform(QStringLiteral("lowercase"), QStringLiteral("KPOP")) != QStringLiteral("kpop")) {
    return fail("lowercase transform mismatch");
  }
  if (ActionRunner::runBuiltinTransform(QStringLiteral("titlecase"), QStringLiteral("hello kde")) != QStringLiteral("Hello Kde")) {
    return fail("titlecase transform mismatch");
  }
  if (ActionRunner::runBuiltinTransform(QStringLiteral("camelcase"), QStringLiteral("hello_kde-plasma")) != QStringLiteral("helloKdePlasma")) {
    return fail("camelcase transform mismatch");
  }
  if (ActionRunner::runBuiltinTransform(QStringLiteral("markdown_code"), QStringLiteral("x")) != QStringLiteral("`x`")) {
    return fail("markdown_code transform mismatch");
  }
  if (ActionRunner::runBuiltinTransform(QStringLiteral("json_minify"), QStringLiteral("{ \"a\": 1 }")) != QStringLiteral("{\"a\":1}")) {
    return fail("json_minify transform mismatch");
  }
  if (ActionRunner::runBuiltinTransform(QStringLiteral("url_decode"), QStringLiteral("hello%20kde")) != QStringLiteral("hello kde")) {
    return fail("url_decode transform mismatch");
  }
  if (ActionRunner::runBuiltinTransform(QStringLiteral("url_encode"), QStringLiteral("hello kde")) != QStringLiteral("hello%20kde")) {
    return fail("url_encode transform mismatch");
  }

  // Test smart detector matching
  EiKeyInjector keyInjector;
  SelectionMonitor monitor(&configManager);
  ActionRunner runner(&configManager, &keyInjector);

  auto hasMatch = [&](const QString &text, const QString &id) {
    const QVariantList list = runner.matchingActions(text);
    for (const QVariant &v : list) {
      if (v.toMap().value(QStringLiteral("id")).toString() == id) {
        return true;
      }
    }
    return false;
  };
  if (!hasMatch(QStringLiteral("https://kde.org"), QStringLiteral("detect-url"))) {
    return fail("detect-url did not match");
  }
  if (!hasMatch(QStringLiteral("user@kde.org"), QStringLiteral("detect-email"))) {
    return fail("detect-email did not match");
  }
  if (!hasMatch(QStringLiteral("#1D99F3"), QStringLiteral("detect-hex"))) {
    return fail("detect-hex did not match");
  }
  if (!hasMatch(QStringLiteral("1765390000"), QStringLiteral("detect-timestamp"))) {
    return fail("detect-timestamp did not match");
  }
  if (!hasMatch(QStringLiteral("{\"kpop\":true}"), QStringLiteral("tx-json-minify"))) {
    return fail("tx-json-minify did not match");
  }
  if (!hasMatch(QStringLiteral("hello%20world"), QStringLiteral("tx-url-decode"))) {
    return fail("tx-url-decode did not match");
  }
  if (runner.executeAction(QStringLiteral("tx-count"), QStringLiteral("hello kde plasma")) != QStringLiteral("3w · 16c · 1L")) {
    return fail("word_count mismatch");
  }

  // Test testCustomAction (preserves leading indentation, validates regex)
  {
    const QVariantMap okRes = runner.testCustomAction(
      QStringLiteral("^\\s*hi"),
      QStringLiteral("shell"),
      QStringLiteral("printf '\"%s\"\\n' \"$KPOP_TEXT\""),
      QStringLiteral("  hi")
    );
    if (!okRes.value(QStringLiteral("ok")).toBool()
        || !okRes.value(QStringLiteral("regexMatched")).toBool()
        || okRes.value(QStringLiteral("stdout")).toString() != QStringLiteral("\"  hi\"")) {
      return fail("testCustomAction failed to preserve indentation or match regex");
    }
    const QVariantMap noInject = runner.testCustomAction(
      QString(),
      QStringLiteral("shell"),
      QStringLiteral("printf '%s' '{{TEXT}}'"),
      QStringLiteral("$(echo INJECTED)")
    );
    if (!noInject.value(QStringLiteral("ok")).toBool()
        || noInject.value(QStringLiteral("stdout")).toString() != QStringLiteral("{{TEXT}}")) {
      return fail("testCustomAction expanded {{TEXT}} in shell payload");
    }
    const QVariantMap badRegex = runner.testCustomAction(
      QStringLiteral("[invalid"),
      QStringLiteral("url"),
      QStringLiteral("https://example.org/?q={{QUERY}}"),
      QStringLiteral("hi")
    );
    if (badRegex.value(QStringLiteral("regexValid")).toBool()) {
      return fail("testCustomAction did not flag invalid regex");
    }
    if (configManager.pasteBackendStatus(QStringLiteral("wlcopy")).isEmpty()) {
      return fail("pasteBackendStatus(wlcopy) returned empty");
    }
  }

  // Test bundled App Icon & 4 Light/Dark Tray Icon SVGs
  for (const QString &res : {
         QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/org.kde.kpop.svg"),
         QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/tray-enabled-light.svg"),
         QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/tray-enabled-dark.svg"),
         QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/tray-disabled-light.svg"),
         QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/tray-disabled-dark.svg")}) {
    if (QIcon(res).pixmap(QSize(22, 22)).isNull()) {
      return fail("Bundled app/tray SVG icon failed to render");
    }
  }

  // Test TintedIconProvider (bundled SVGs + theme icon lookup with non-empty pixels)
  auto *provider = new TintedIconProvider();
  for (const QString &icon : {
         QStringLiteral("markdown/eff0f1"),
         QStringLiteral("count/eff0f1"),
         QStringLiteral("dots-vertical/eff0f1"),
         QStringLiteral("theme/edit-copy/eff0f1"),
         QStringLiteral("theme/edit-cut/eff0f1"),
         QStringLiteral("theme/edit-paste/eff0f1")}) {
    QSize outSize;
    const QImage img = provider->requestImage(icon, &outSize, QSize(32, 32));
    bool hasVisiblePixel = false;
    for (int y = 0; y < img.height() && !hasVisiblePixel; ++y) {
      for (int x = 0; x < img.width(); ++x) {
        if (qAlpha(img.pixel(x, y)) > 0) {
          hasVisiblePixel = true;
          break;
        }
      }
    }
    if (img.isNull() || img.width() != 32 || img.height() != 32 || !hasVisiblePixel) {
      delete provider;
      return fail("TintedIconProvider returned empty or invalid image");
    }
  }

  // Test QML module loading (pure QtQuick PopBar + Kirigami SettingsWindow)
  UpdateChecker updateChecker;
  QQmlApplicationEngine engine;
  engine.addImageProvider(QStringLiteral("kpop-icon"), provider);
  engine.rootContext()->setContextProperty(QStringLiteral("configManager"), &configManager);
  engine.rootContext()->setContextProperty(QStringLiteral("selectionMonitor"), &monitor);
  engine.rootContext()->setContextProperty(QStringLiteral("actionRunner"), &runner);
  engine.rootContext()->setContextProperty(QStringLiteral("updateChecker"), &updateChecker);
  engine.rootContext()->setContextProperty(QStringLiteral("recentWindowClasses"), QStringList{});

  engine.loadFromModule(QStringLiteral("org.kde.kpop"), QStringLiteral("PopBar"));
  if (engine.rootObjects().size() != 1) {
    return fail("Failed to load PopBar QML");
  }
  engine.loadFromModule(QStringLiteral("org.kde.kpop"), QStringLiteral("SettingsWindow"));
  if (engine.rootObjects().size() != 2) {
    return fail("Failed to load SettingsWindow QML");
  }

  // Test IPC control slots on SelectionMonitor
  {
    int quitCount = 0;
    QString lastActionId;
    QString lastActionText;
    QObject::connect(&monitor, &SelectionMonitor::quitRequested, &monitor, [&]() { ++quitCount; });
    QObject::connect(
      &monitor,
      &SelectionMonitor::actionRequested,
      &monitor,
      [&](const QString &id, const QString &text) {
        lastActionId = id;
        lastActionText = text;
      }
    );

    monitor.triggerWithText(QStringLiteral("x"));
    if (!monitor.visible() || monitor.currentText() != QStringLiteral("x")) {
      return fail("triggerWithText did not show bar or bypass minChars");
    }
    monitor.runAction(QStringLiteral("core-copy"));
    if (lastActionId != QStringLiteral("core-copy") || lastActionText != QStringLiteral("x")) {
      return fail("runAction did not emit actionRequested with currentText");
    }
    monitor.runActionOnText(QStringLiteral("tx-uppercase"), QStringLiteral("kpop"));
    if (lastActionId != QStringLiteral("tx-uppercase") || lastActionText != QStringLiteral("kpop")) {
      return fail("runActionOnText did not emit actionRequested");
    }
    monitor.setAutoPopupEnabled(false);
    if (configManager.autoPopupEnabled() || monitor.visible()) {
      return fail("setAutoPopupEnabled(false) did not disable auto-popup and dismiss");
    }
    monitor.toggleAutoPopup();
    if (!configManager.autoPopupEnabled()) {
      return fail("toggleAutoPopup did not re-enable auto-popup");
    }
    monitor.reloadConfig();
    monitor.quit();
    if (quitCount != 1) {
      return fail("quit did not emit quitRequested");
    }
  }

  // Test TrayController creation & clean teardown
  {
    TrayController tray(&configManager, &monitor);
    app.processEvents();
  }

  std::fprintf(stdout, "kpop smoke-test PASSED\n");
  return 0;
}
