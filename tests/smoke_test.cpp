#include <QApplication>
#include <QDir>
#include <QFile>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest/QtTest>

#include "ActionRunner.h"
#include "ConfigManager.h"
#include "EiKeyInjector.h"
#include "SelectionMonitor.h"
#include "TintedIconProvider.h"
#include "TrayController.h"
#include "UpdateChecker.h"

class KPopSmokeTest : public QObject
{
  Q_OBJECT

private:
  QTemporaryDir m_tmpDir;

  static void resetConfigHome(const QString &path)
  {
    qputenv("XDG_CONFIG_HOME", path.toUtf8());
  }

  static void loadTestConfig(ConfigManager &cfg)
  {
    const QString testCfg = qEnvironmentVariable("KPOP_TEST_CONFIG");
    if (!testCfg.isEmpty() && QFile::exists(testCfg)) {
      QVERIFY2(cfg.loadFromFile(testCfg), "ConfigManager::loadFromFile failed");
    }
    QVERIFY2(!cfg.extensions().isEmpty(), "No extensions loaded");
  }

private Q_SLOTS:
  void initTestCase()
  {
    QCoreApplication::setApplicationName(QStringLiteral("kpop"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("KPop"));
    QCoreApplication::setApplicationVersion(QStringLiteral(KPOP_VERSION));
    QCoreApplication::setOrganizationDomain(QStringLiteral("kde.org"));
    QGuiApplication::setDesktopFileName(QStringLiteral("org.kde.kpop"));
    QGuiApplication::setQuitOnLastWindowClosed(false);

    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
      QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
    }

    QVERIFY2(m_tmpDir.isValid(), "Could not create temporary config directory");
    resetConfigHome(m_tmpDir.path());
  }

  void testConfigAndAutostart()
  {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    resetConfigHome(dir.path());

    ConfigManager configManager(false);
    loadTestConfig(configManager);

    // XDG autostart enable/disable
    const QString autostartPath = dir.path() + QStringLiteral("/autostart/org.kde.kpop.desktop");
    QVERIFY(configManager.setAutostartEnabled(true));
    QVERIFY(configManager.autostartEnabled());
    QVERIFY(QFile::exists(autostartPath));

    configManager.refreshAutostartState();
    QVERIFY(configManager.autostartEnabled());

    QVERIFY(configManager.setAutostartEnabled(false));
    QVERIFY(!configManager.autostartEnabled());
    QVERIFY(!QFile::exists(autostartPath));

    // Per-file custom action CRUD
    QVERIFY(configManager.addCustomAction(
      QStringLiteral("Smoke Test Action"),
      QStringLiteral("Smoke"),
      QStringLiteral("shell"),
      QStringLiteral("echo ok"),
      QString(),
      QStringLiteral("copy"),
      false
    ));
    const QString smokeActionPath = configManager.customActionsDir()
      + QStringLiteral("/custom-smoke-test-action.json");
    QVERIFY(QFile::exists(smokeActionPath));

    QVERIFY(configManager.updateCustomAction(
      QStringLiteral("custom-smoke-test-action"),
      QStringLiteral("Smoke Updated"),
      QStringLiteral("Smoke2"),
      QStringLiteral("url"),
      QStringLiteral("https://example.org/?q={{QUERY}}"),
      QStringLiteral("^test$"),
      QStringLiteral("open"),
      true
    ));
    QVERIFY(QFile::exists(smokeActionPath));

    QVERIFY(configManager.removeCustomAction(QStringLiteral("custom-smoke-test-action")));
    QVERIFY(!QFile::exists(smokeActionPath));

    // v3 -> v4 inline custom action migration into per-file actions/
    QTemporaryDir migrateTmp;
    QVERIFY(migrateTmp.isValid());
    resetConfigHome(migrateTmp.path());
    const QString kpopDir = migrateTmp.path() + QStringLiteral("/kpop");
    QVERIFY(QDir().mkpath(kpopDir));
    QFile v3File(kpopDir + QStringLiteral("/extensions.json"));
    QVERIFY(v3File.open(QIODevice::WriteOnly | QIODevice::Truncate));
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
    QVERIFY(QFile::exists(migratedPath));
    QVERIFY(!migratedMgr.pasteBackendStatus(QStringLiteral("wlcopy")).isEmpty());

    resetConfigHome(m_tmpDir.path());
  }

  void testUpdateChecker()
  {
    QVERIFY(UpdateChecker::isNewerVersion(QStringLiteral("v0.1.5"), QStringLiteral("0.1.4")));
    QVERIFY(UpdateChecker::isNewerVersion(QStringLiteral("v0.2.0"), QStringLiteral("0.1.9")));
    QVERIFY(UpdateChecker::isNewerVersion(QStringLiteral("1.0.0"), QStringLiteral("0.9.9")));
    QVERIFY(!UpdateChecker::isNewerVersion(QStringLiteral("v0.1.4"), QStringLiteral("0.1.4")));
    QVERIFY(!UpdateChecker::isNewerVersion(QStringLiteral("v0.1.3"), QStringLiteral("0.1.4")));
  }

  void testBuiltinTransformsAndDetectors()
  {
    resetConfigHome(m_tmpDir.path());
    ConfigManager configManager(false);
    loadTestConfig(configManager);

    QCOMPARE(ActionRunner::runBuiltinTransform(QStringLiteral("uppercase"), QStringLiteral("kpop")), QStringLiteral("KPOP"));
    QCOMPARE(ActionRunner::runBuiltinTransform(QStringLiteral("lowercase"), QStringLiteral("KPOP")), QStringLiteral("kpop"));
    QCOMPARE(ActionRunner::runBuiltinTransform(QStringLiteral("titlecase"), QStringLiteral("hello kde")), QStringLiteral("Hello Kde"));
    QCOMPARE(ActionRunner::runBuiltinTransform(QStringLiteral("camelcase"), QStringLiteral("hello_kde-plasma")), QStringLiteral("helloKdePlasma"));
    QCOMPARE(ActionRunner::runBuiltinTransform(QStringLiteral("markdown_code"), QStringLiteral("x")), QStringLiteral("`x`"));
    QCOMPARE(ActionRunner::runBuiltinTransform(QStringLiteral("json_minify"), QStringLiteral("{ \"a\": 1 }")), QStringLiteral("{\"a\":1}"));
    QCOMPARE(ActionRunner::runBuiltinTransform(QStringLiteral("url_decode"), QStringLiteral("hello%20kde")), QStringLiteral("hello kde"));
    QCOMPARE(ActionRunner::runBuiltinTransform(QStringLiteral("url_encode"), QStringLiteral("hello kde")), QStringLiteral("hello%20kde"));

    EiKeyInjector keyInjector;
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

    QVERIFY(hasMatch(QStringLiteral("https://kde.org"), QStringLiteral("detect-url")));
    QVERIFY(hasMatch(QStringLiteral("user@kde.org"), QStringLiteral("detect-email")));
    QVERIFY(hasMatch(QStringLiteral("#1D99F3"), QStringLiteral("detect-hex")));
    QVERIFY(hasMatch(QStringLiteral("1765390000"), QStringLiteral("detect-timestamp")));
    QVERIFY(hasMatch(QStringLiteral("{\"kpop\":true}"), QStringLiteral("tx-json-minify")));
    QVERIFY(hasMatch(QStringLiteral("hello%20world"), QStringLiteral("tx-url-decode")));
    QCOMPARE(runner.executeAction(QStringLiteral("tx-count"), QStringLiteral("hello kde plasma")), QStringLiteral("3w · 16c · 1L"));
  }

  void testCustomActionExecution()
  {
    resetConfigHome(m_tmpDir.path());
    ConfigManager configManager(false);
    loadTestConfig(configManager);
    EiKeyInjector keyInjector;
    ActionRunner runner(&configManager, &keyInjector);

    // Preserves leading indentation & validates regex
    const QVariantMap okRes = runner.testCustomAction(
      QStringLiteral("^\\s*hi"),
      QStringLiteral("shell"),
      QStringLiteral("printf '\"%s\"\\n' \"$KPOP_TEXT\""),
      QStringLiteral("  hi")
    );
    QVERIFY(okRes.value(QStringLiteral("ok")).toBool());
    QVERIFY(okRes.value(QStringLiteral("regexMatched")).toBool());
    QCOMPARE(okRes.value(QStringLiteral("stdout")).toString(), QStringLiteral("\"  hi\""));

    // Does not expand {{TEXT}} in shell payload
    const QVariantMap noInject = runner.testCustomAction(
      QString(),
      QStringLiteral("shell"),
      QStringLiteral("printf '%s' '{{TEXT}}'"),
      QStringLiteral("$(echo INJECTED)")
    );
    QVERIFY(noInject.value(QStringLiteral("ok")).toBool());
    QCOMPARE(noInject.value(QStringLiteral("stdout")).toString(), QStringLiteral("{{TEXT}}"));

    // Invalid regex detection
    const QVariantMap badRegex = runner.testCustomAction(
      QStringLiteral("[invalid"),
      QStringLiteral("url"),
      QStringLiteral("https://example.org/?q={{QUERY}}"),
      QStringLiteral("hi")
    );
    QVERIFY(!badRegex.value(QStringLiteral("regexValid")).toBool());

    // {{QUERY}} percent-encoding with spaces, '&', and '#'
    const QVariantMap encodedUrl = runner.testCustomAction(
      QString(),
      QStringLiteral("url"),
      QStringLiteral("https://example.org/?q={{QUERY}}"),
      QStringLiteral("hello & #world")
    );
    QVERIFY(encodedUrl.value(QStringLiteral("ok")).toBool());
    QCOMPARE(
      encodedUrl.value(QStringLiteral("stdout")).toString(),
      QStringLiteral("https://example.org/?q=hello%20%26%20%23world")
    );

    // Non-zero exit code and stderr capture
    const QVariantMap failRes = runner.testCustomAction(
      QString(),
      QStringLiteral("shell"),
      QStringLiteral("echo oops >&2; exit 42"),
      QStringLiteral("x")
    );
    QVERIFY(!failRes.value(QStringLiteral("ok")).toBool());
    QCOMPARE(failRes.value(QStringLiteral("exitCode")).toInt(), 42);
    QCOMPARE(failRes.value(QStringLiteral("stderr")).toString(), QStringLiteral("oops"));

    // 2s timeout handling
    const QVariantMap timeoutRes = runner.testCustomAction(
      QString(),
      QStringLiteral("shell"),
      QStringLiteral("sleep 5"),
      QStringLiteral("x")
    );
    QVERIFY(!timeoutRes.value(QStringLiteral("ok")).toBool());
    QVERIFY(timeoutRes.value(QStringLiteral("stderr")).toString().contains(QStringLiteral("Timed out")));
  }

  void testSelectionMonitorFilteringAndIpc()
  {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    resetConfigHome(dir.path());

    ConfigManager configManager(false);
    loadTestConfig(configManager);
    SelectionMonitor monitor(&configManager);

    // Length gating (minChars/maxChars)
    QVERIFY(configManager.saveGeneralSettings(
      true, 140, 3, 10, 6500, true, QStringLiteral("https://duckduckgo.com/?q={{QUERY}}"), QStringLiteral("selection")
    ));
    QVERIFY(!monitor.acceptsSelectionText(QStringLiteral("ab")));
    QVERIFY(monitor.acceptsSelectionText(QStringLiteral("abc")));
    QVERIFY(monitor.acceptsSelectionText(QStringLiteral("1234567890")));
    QVERIFY(!monitor.acceptsSelectionText(QStringLiteral("12345678901")));

    // Window-class exclusions & allow-list
    QVERIFY(configManager.addExcludedWindowClass(QStringLiteral("org.example.Secret")));
    monitor.updatePointerContext(100, 100, QStringLiteral("org.example.Secret"));
    QVERIFY(!monitor.isWindowAllowed());

    monitor.updatePointerContext(100, 100, QStringLiteral("org.example.Editor"));
    QVERIFY(monitor.isWindowAllowed());

    QVERIFY(configManager.addAllowedWindowClass(QStringLiteral("org.example.Browser")));
    QVERIFY(!monitor.isWindowAllowed());
    monitor.updatePointerContext(100, 100, QStringLiteral("org.example.Browser"));
    QVERIFY(monitor.isWindowAllowed());

    // IPC control slots & signals (manual trigger bypasses minChars and window filters)
    monitor.updatePointerContext(100, 100, QStringLiteral("org.example.Secret"));
    QVERIFY(!monitor.isWindowAllowed());

    QSignalSpy actionSpy(&monitor, &SelectionMonitor::actionRequested);
    QSignalSpy quitSpy(&monitor, &SelectionMonitor::quitRequested);

    monitor.triggerWithText(QStringLiteral("x"));
    QVERIFY(monitor.visible());
    QCOMPARE(monitor.currentText(), QStringLiteral("x"));

    monitor.runAction(QStringLiteral("core-copy"));
    QCOMPARE(actionSpy.count(), 1);
    QCOMPARE(actionSpy.at(0).at(0).toString(), QStringLiteral("core-copy"));
    QCOMPARE(actionSpy.at(0).at(1).toString(), QStringLiteral("x"));

    monitor.runActionOnText(QStringLiteral("tx-uppercase"), QStringLiteral("kpop"));
    QCOMPARE(actionSpy.count(), 2);
    QCOMPARE(actionSpy.at(1).at(0).toString(), QStringLiteral("tx-uppercase"));
    QCOMPARE(actionSpy.at(1).at(1).toString(), QStringLiteral("kpop"));

    monitor.setAutoPopupEnabled(false);
    QVERIFY(!configManager.autoPopupEnabled());
    QVERIFY(!monitor.visible());

    monitor.toggleAutoPopup();
    QVERIFY(configManager.autoPopupEnabled());

    monitor.reloadConfig();
    monitor.quit();
    QCOMPARE(quitSpy.count(), 1);

    resetConfigHome(m_tmpDir.path());
  }

  void testIconsQmlAndTray()
  {
    resetConfigHome(m_tmpDir.path());
    ConfigManager configManager(false);
    loadTestConfig(configManager);
    EiKeyInjector keyInjector;
    SelectionMonitor monitor(&configManager);
    ActionRunner runner(&configManager, &keyInjector);

    // Bundled App Icon & 4 Light/Dark Tray Icon SVGs
    for (const QString &res : {
           QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/org.kde.kpop.svg"),
           QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/tray-enabled-light.svg"),
           QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/tray-enabled-dark.svg"),
           QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/tray-disabled-light.svg"),
           QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/tray-disabled-dark.svg")}) {
      QVERIFY2(!QIcon(res).pixmap(QSize(22, 22)).isNull(), "Bundled app/tray SVG icon failed to render");
    }

    // TintedIconProvider (bundled SVGs + theme icon lookup with non-empty pixels)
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
      QVERIFY2(
        !img.isNull() && img.width() == 32 && img.height() == 32 && hasVisiblePixel,
        "TintedIconProvider returned empty or invalid image"
      );
    }

    // QML module loading (pure QtQuick PopBar + Kirigami SettingsWindow)
    UpdateChecker updateChecker;
    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("kpop-icon"), provider);
    engine.rootContext()->setContextProperty(QStringLiteral("configManager"), &configManager);
    engine.rootContext()->setContextProperty(QStringLiteral("selectionMonitor"), &monitor);
    engine.rootContext()->setContextProperty(QStringLiteral("actionRunner"), &runner);
    engine.rootContext()->setContextProperty(QStringLiteral("updateChecker"), &updateChecker);
    engine.rootContext()->setContextProperty(QStringLiteral("recentWindowClasses"), QStringList{});

    engine.loadFromModule(QStringLiteral("org.kde.kpop"), QStringLiteral("PopBar"));
    QCOMPARE(engine.rootObjects().size(), 1);
    engine.loadFromModule(QStringLiteral("org.kde.kpop"), QStringLiteral("SettingsWindow"));
    QCOMPARE(engine.rootObjects().size(), 2);

    // TrayController creation & clean teardown
    {
      TrayController tray(&configManager, &monitor);
      QCoreApplication::processEvents();
    }
  }
};

QTEST_MAIN(KPopSmokeTest)
#include "smoke_test.moc"
