#include <QtTest>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "ActionRunner.h"
#include "ConfigManager.h"
#include "SelectionMonitor.h"

static QByteArray sampleCustomConfigJson()
{
  return QByteArrayLiteral(
    "{"
    "\"appName\":\"KPopCustom\","
    "\"searchEngineUrl\":\"https://kagi.com/search?q={{QUERY}}\","
    "\"trigger\":{\"autoPopupEnabled\":false,\"debounceMs\":250,\"minChars\":3,\"maxChars\":500,\"dismissTimeoutMs\":4000,\"klipperFallback\":false},"
    "\"wayland\":{\"layerLevel\":\"top\",\"cursorOffsetY\":24,\"popupTheme\":\"breeze-dark\",\"pasteBackend\":\"wlcopy\"},"
    "\"excludedWindowClasses\":[\"Alacritty\"],"
    "\"actions\":[{\"id\":\"core-copy\",\"name\":\"Copy\",\"shortLabel\":\"Copy\",\"category\":\"core\","
    "\"enabled\":true,\"iconKey\":\"copy\",\"matchRegex\":\"\",\"executionKind\":\"clipboard_copy\","
    "\"payload\":\"\",\"outputBehavior\":\"copy\"}]"
    "}"
  );
}

class TestKPopCore : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void loadsDefaultConfigAndCustomOverrides()
  {
    ConfigManager cfg;
    const QString defaultPath = QStringLiteral(KPOP_SOURCE_DIR "/config/extensions.json");
    QVERIFY(cfg.loadFromFile(defaultPath));
    QCOMPARE(cfg.settings().appName, QStringLiteral("KPop"));
    QCOMPARE(cfg.settings().debounceMs, 140);
    QCOMPARE(cfg.settings().klipperFallback, true);
    QCOMPARE(cfg.settings().popupTheme, QStringLiteral("system"));
    QCOMPARE(cfg.settings().pasteBackend, QStringLiteral("libei"));
    QCOMPARE(cfg.extensions().size(), 16);

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString customPath = tmp.filePath(QStringLiteral("extensions.json"));
    QFile out(customPath);
    QVERIFY(out.open(QIODevice::WriteOnly));
    out.write(sampleCustomConfigJson());
    out.close();

    QVERIFY(cfg.loadFromFile(customPath));
    QCOMPARE(cfg.settings().appName, QStringLiteral("KPopCustom"));
    QCOMPARE(cfg.settings().autoPopupEnabled, false);
    QCOMPARE(cfg.settings().debounceMs, 250);
    QCOMPARE(cfg.settings().minChars, 3);
    QCOMPARE(cfg.settings().maxChars, 500);
    QCOMPARE(cfg.settings().klipperFallback, false);
    QCOMPARE(cfg.settings().layerLevel, QStringLiteral("top"));
    QCOMPARE(cfg.settings().cursorOffsetY, 24);
    QCOMPARE(cfg.settings().popupTheme, QStringLiteral("breeze-dark"));
    QCOMPARE(cfg.settings().pasteBackend, QStringLiteral("wlcopy"));
    QCOMPARE(cfg.settings().searchEngineUrl, QStringLiteral("https://kagi.com/search?q={{QUERY}}"));
    QCOMPARE(cfg.settings().excludedWindowClasses, QStringList{QStringLiteral("Alacritty")});
    QCOMPARE(cfg.extensions().size(), 1);
  }

  void matchesSmartDetectorsAccurately()
  {
    ConfigManager cfg;
    QVERIFY(cfg.loadFromFile(QStringLiteral(KPOP_SOURCE_DIR "/config/extensions.json")));
    ActionRunner runner(&cfg);

    auto idsFor = [&runner](const QString &text) {
      QStringList ids;
      const QVariantList list = runner.matchingActions(text);
      for (const QVariant &v : list) {
        ids.append(v.toMap().value(QStringLiteral("id")).toString());
      }
      return ids;
    };

    const QStringList urlIds = idsFor(QStringLiteral("https://kde.org/?utm_source=test"));
    QVERIFY(urlIds.contains(QStringLiteral("detect-url")));
    QVERIFY(urlIds.contains(QStringLiteral("custom-clean-url")));
    QVERIFY(!urlIds.contains(QStringLiteral("detect-email")));

    const QStringList emailIds = idsFor(QStringLiteral("plasma-devel@kde.org"));
    QVERIFY(emailIds.contains(QStringLiteral("detect-email")));
    QVERIFY(!emailIds.contains(QStringLiteral("detect-url")));

    const QStringList hexIds = idsFor(QStringLiteral("#1D99F3"));
    QVERIFY(hexIds.contains(QStringLiteral("detect-hex")));

    const QStringList pathIds = idsFor(QStringLiteral("~/.config/kpop/extensions.json"));
    QVERIFY(pathIds.contains(QStringLiteral("detect-path")));

    const QStringList jsonIds = idsFor(QStringLiteral("{\"a\":1}"));
    QVERIFY(jsonIds.contains(QStringLiteral("tx-json")));
  }

  void runsBuiltinTransformsCorrectly()
  {
    QCOMPARE(
      ActionRunner::runBuiltinTransform(QStringLiteral("uppercase"), QStringLiteral("hello kde")),
      QStringLiteral("HELLO KDE")
    );
    QCOMPARE(
      ActionRunner::runBuiltinTransform(QStringLiteral("lowercase"), QStringLiteral("HELLO KDE")),
      QStringLiteral("hello kde")
    );
    QCOMPARE(
      ActionRunner::runBuiltinTransform(QStringLiteral("titlecase"), QStringLiteral("hello kde plasma")),
      QStringLiteral("Hello Kde Plasma")
    );
    QCOMPARE(
      ActionRunner::runBuiltinTransform(QStringLiteral("camelcase"), QStringLiteral("hello_kde-plasma world")),
      QStringLiteral("helloKdePlasmaWorld")
    );
    QCOMPARE(
      ActionRunner::runBuiltinTransform(QStringLiteral("markdown_code"), QStringLiteral("kpop")),
      QStringLiteral("`kpop`")
    );
    QCOMPARE(
      ActionRunner::runBuiltinTransform(QStringLiteral("markdown_code"), QStringLiteral("line1\nline2")),
      QStringLiteral("```\nline1\nline2\n```")
    );
    const QString pretty = ActionRunner::runBuiltinTransform(
      QStringLiteral("json_pretty"),
      QStringLiteral("{\"a\":1,\"b\":true}")
    );
    QVERIFY(pretty.contains(QLatin1Char('\n')));
    QVERIFY(pretty.contains(QStringLiteral("\"a\": 1")));
  }

  void filtersExcludedWindowsAndBounds()
  {
    ConfigManager cfg;
    QVERIFY(cfg.loadFromFile(QStringLiteral(KPOP_SOURCE_DIR "/config/extensions.json")));
    SelectionMonitor monitor(&cfg);

    monitor.updatePointerContext(100, 200, QStringLiteral("org.kde.konsole"));
    QVERIFY(monitor.isExcludedWindow());

    monitor.updatePointerContext(100, 200, QStringLiteral("org.kde.kate"));
    QVERIFY(!monitor.isExcludedWindow());

    QVERIFY(!monitor.acceptsSelectionText(QStringLiteral("a")));
    QVERIFY(monitor.acceptsSelectionText(QStringLiteral("ab")));
    QVERIFY(!monitor.acceptsSelectionText(QString(4001, QLatin1Char('x'))));
  }

  void resolvesKlipperFallbackAndDeduplicates()
  {
    ConfigManager cfg;
    QVERIFY(cfg.loadFromFile(QStringLiteral(KPOP_SOURCE_DIR "/config/extensions.json")));
    SelectionMonitor monitor(&cfg);

    QString klipperValue = QStringLiteral("fresh from klipper");
    monitor.setKlipperReader([&klipperValue]() { return klipperValue; });

    // Seed with a previously observed value (e.g., from ActionRunner self-write)
    monitor.recordObservedClipboard(QStringLiteral("stale text"));
    QCOMPARE(monitor.lastObservedClipboardKey(), QStringLiteral("stale text"));

    // 1. Stale primary selection falls back to fresh Klipper contents
    QCOMPARE(
      monitor.resolveSelectionCandidate(QStringLiteral("stale text"), QString(), false),
      QStringLiteral("fresh from klipper")
    );

    // 2. Empty primary selection falls back to fresh Klipper contents
    QCOMPARE(
      monitor.resolveSelectionCandidate(QString(), QString(), false),
      QStringLiteral("fresh from klipper")
    );

    // 3. When both primary and Klipper match lastObservedClipboardKey, auto-popup is suppressed
    klipperValue = QStringLiteral("stale text");
    QCOMPARE(
      monitor.resolveSelectionCandidate(QStringLiteral("stale text"), QString(), false),
      QString()
    );

    // 4. Manual trigger (allowDuplicate = true) still resolves via Klipper even if duplicate
    QCOMPARE(
      monitor.resolveSelectionCandidate(QString(), QString(), true),
      QStringLiteral("stale text")
    );

    // 5. Disabling klipperFallback prevents fallback on empty/stale primary selection
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString customPath = tmp.filePath(QStringLiteral("extensions.json"));
    QFile out(customPath);
    QVERIFY(out.open(QIODevice::WriteOnly));
    out.write(sampleCustomConfigJson());
    out.close();
    QVERIFY(cfg.loadFromFile(customPath));

    klipperValue = QStringLiteral("blocked klipper text");
    QCOMPARE(
      monitor.resolveSelectionCandidate(QString(), QString(), false),
      QString()
    );
    QCOMPARE(
      monitor.resolveSelectionCandidate(QString(), QString(), true),
      QString()
    );
  }

  void exposesIconOnlyDefaultsAndPersistsSettings()
  {
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString cfgPath = tmp.filePath(QStringLiteral("extensions.json"));
    QVERIFY(QFile::copy(QStringLiteral(KPOP_SOURCE_DIR "/config/extensions.json"), cfgPath));

    ConfigManager cfg;
    cfg.setWritableConfigPath(cfgPath);
    QVERIFY(cfg.loadFromFile(cfgPath));

    ActionRunner runner(&cfg);
    const QVariantList matched = runner.matchingActions(QStringLiteral("hello world"));
    bool sawCopy = false;
    bool sawCut = false;
    bool sawPaste = false;
    bool sawSearch = false;
    for (const QVariant &v : matched) {
      const QVariantMap m = v.toMap();
      const QString id = m.value(QStringLiteral("id")).toString();
      if (id == QStringLiteral("core-copy")) {
        sawCopy = true;
        QCOMPARE(m.value(QStringLiteral("iconOnly")).toBool(), true);
        QCOMPARE(m.value(QStringLiteral("iconName")).toString(), QStringLiteral("edit-copy"));
      } else if (id == QStringLiteral("core-cut")) {
        sawCut = true;
        QCOMPARE(m.value(QStringLiteral("iconOnly")).toBool(), true);
        QCOMPARE(m.value(QStringLiteral("iconName")).toString(), QStringLiteral("edit-cut"));
      } else if (id == QStringLiteral("core-paste")) {
        sawPaste = true;
        QCOMPARE(m.value(QStringLiteral("iconOnly")).toBool(), true);
        QCOMPARE(m.value(QStringLiteral("iconName")).toString(), QStringLiteral("edit-paste"));
      } else if (id == QStringLiteral("core-search")) {
        sawSearch = true;
        QCOMPARE(m.value(QStringLiteral("iconOnly")).toBool(), false);
      }
    }
    QVERIFY(sawCopy && sawCut && sawPaste && sawSearch);

    // Toggle action enabled/iconOnly, reorder within category, save dismissTimeoutMs = 0
    QVERIFY(cfg.setActionEnabled(QStringLiteral("core-search"), false));
    QVERIFY(cfg.setActionIconOnly(QStringLiteral("core-copy"), false));
    QVERIFY(cfg.moveAction(QStringLiteral("core-cut"), -1));
    QVERIFY(cfg.saveGeneralSettings(true, 120, 2, 3000, 0, true, QStringLiteral("https://kagi.com/search?q={{QUERY}}")));
    QVERIFY(cfg.addExcludedWindowClass(QStringLiteral("Alacritty")));
    QVERIFY(cfg.removeExcludedWindowClass(QStringLiteral("org.kde.konsole")));

    // Reload into a fresh ConfigManager and verify persistence
    ConfigManager reloaded;
    QVERIFY(reloaded.loadFromFile(cfgPath));
    QCOMPARE(reloaded.dismissTimeoutMs(), 0);
    QCOMPARE(reloaded.debounceMs(), 120);
    QCOMPARE(reloaded.searchEngineUrl(), QStringLiteral("https://kagi.com/search?q={{QUERY}}"));
    QVERIFY(reloaded.excludedWindowClasses().contains(QStringLiteral("Alacritty")));
    QVERIFY(!reloaded.excludedWindowClasses().contains(QStringLiteral("org.kde.konsole")));
    QCOMPARE(reloaded.allExtensions().first().id, QStringLiteral("core-cut"));
    for (const ExtensionEntry &e : reloaded.allExtensions()) {
      if (e.id == QStringLiteral("core-search")) QCOMPARE(e.enabled, false);
      if (e.id == QStringLiteral("core-copy")) QCOMPARE(e.iconOnly, false);
    }
  }

  void pausesDismissTimerOnHoverAndHandlesAutostart()
  {
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString cfgPath = tmp.filePath(QStringLiteral("extensions.json"));
    QVERIFY(QFile::copy(QStringLiteral(KPOP_SOURCE_DIR "/config/extensions.json"), cfgPath));

    ConfigManager cfg;
    cfg.setWritableConfigPath(cfgPath);
    QVERIFY(cfg.loadFromFile(cfgPath));

    // Verify autostart toggle via injected systemctl runner
    bool enabledState = false;
    cfg.setSystemctlRunner([&enabledState](const QStringList &args) {
      if (args.contains(QStringLiteral("is-enabled"))) return enabledState ? 0 : 1;
      if (args.contains(QStringLiteral("enable"))) { enabledState = true; return 0; }
      if (args.contains(QStringLiteral("disable"))) { enabledState = false; return 0; }
      return 1;
    });
    QCOMPARE(cfg.autostartEnabled(), false);
    QVERIFY(cfg.setAutostartEnabled(true));
    QCOMPARE(cfg.autostartEnabled(), true);
    QVERIFY(cfg.setAutostartEnabled(false));
    QCOMPARE(cfg.autostartEnabled(), false);

    // Verify hover pause & dismissTimeoutMs = 0
    SelectionMonitor monitor(&cfg);
    monitor.setKlipperReader([]() { return QStringLiteral("hover test text"); });
    monitor.triggerManually();
    QVERIFY(monitor.visible());
    QVERIFY(monitor.isDismissTimerActive());

    monitor.setHovered(true);
    QVERIFY(!monitor.isDismissTimerActive());

    monitor.setHovered(false);
    QVERIFY(monitor.isDismissTimerActive());

    // Setting dismissTimeoutMs = 0 disables auto-dismiss timer
    QVERIFY(cfg.saveGeneralSettings(true, 140, 2, 4000, 0, true, cfg.searchEngineUrl()));
    QVERIFY(!monitor.isDismissTimerActive());
    monitor.setHovered(true);
    monitor.setHovered(false);
    QVERIFY(!monitor.isDismissTimerActive());
  }

  void persistsAndResetsCustomPopupColors()
  {
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString cfgPath = tmp.filePath(QStringLiteral("extensions.json"));
    QVERIFY(QFile::copy(QStringLiteral(KPOP_SOURCE_DIR "/config/extensions.json"), cfgPath));

    ConfigManager cfg;
    cfg.setWritableConfigPath(cfgPath);
    QVERIFY(cfg.loadFromFile(cfgPath));

    QVERIFY(cfg.saveWaylandSettings(QStringLiteral("overlay"), 16, QStringLiteral("custom"), QStringLiteral("libei")));
    QVERIFY(!cfg.saveCustomColors(QStringLiteral("not-a-color"), QStringLiteral("#222222"), QStringLiteral("#ffffff"), QStringLiteral("#ff00aa")));
    QVERIFY(cfg.saveCustomColors(QStringLiteral("#101418"), QStringLiteral("#2a313a"), QStringLiteral("#f5f7fa"), QStringLiteral("#e91e63")));

    ConfigManager reloaded;
    QVERIFY(reloaded.loadFromFile(cfgPath));
    QCOMPARE(reloaded.popupTheme(), QStringLiteral("custom"));
    QCOMPARE(reloaded.customBgColor(), QStringLiteral("#101418"));
    QCOMPARE(reloaded.customBorderColor(), QStringLiteral("#2A313A"));
    QCOMPARE(reloaded.customTextColor(), QStringLiteral("#F5F7FA"));
    QCOMPARE(reloaded.customHoverColor(), QStringLiteral("#E91E63"));

    QVERIFY(cfg.resetCustomColors());
    QCOMPARE(cfg.customBgColor(), QStringLiteral("#1B1E20"));
    QCOMPARE(cfg.customBorderColor(), QStringLiteral("#31363B"));
    QCOMPARE(cfg.customTextColor(), QStringLiteral("#EFF0F1"));
    QCOMPARE(cfg.customHoverColor(), QStringLiteral("#1D99F3"));
  }

  void enforcesRulesTriggerModesCustomActionsAndIcons()
  {
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString cfgPath = tmp.filePath(QStringLiteral("extensions.json"));
    QVERIFY(QFile::copy(QStringLiteral(KPOP_SOURCE_DIR "/config/extensions.json"), cfgPath));

    ConfigManager cfg;
    cfg.setWritableConfigPath(cfgPath);
    QVERIFY(cfg.loadFromFile(cfgPath));

    // Pin to Klipper is removed; 3 disabled custom examples are present
    int customCount = 0;
    for (const ExtensionEntry &e : cfg.allExtensions()) {
      QVERIFY(e.id != QStringLiteral("custom-klipper"));
      if (e.category == QStringLiteral("custom")) ++customCount;
    }
    QVERIFY(customCount >= 5);

    // Markdown (M↓) and Count (+?) default to iconOnly + bundled SVG URLs
    ActionRunner runner(&cfg);
    const QVariantList matched = runner.matchingActions(QStringLiteral("hello world\nsecond line"));
    bool sawMd = false;
    bool sawCount = false;
    for (const QVariant &v : matched) {
      const QVariantMap m = v.toMap();
      const QString id = m.value(QStringLiteral("id")).toString();
      if (id == QStringLiteral("tx-markdown")) {
        sawMd = true;
        QCOMPARE(m.value(QStringLiteral("iconOnly")).toBool(), true);
        QVERIFY(m.value(QStringLiteral("iconName")).toString().endsWith(QStringLiteral("markdown.svg")));
      } else if (id == QStringLiteral("tx-count")) {
        sawCount = true;
        QCOMPARE(m.value(QStringLiteral("iconOnly")).toBool(), true);
        QVERIFY(m.value(QStringLiteral("iconName")).toString().endsWith(QStringLiteral("count.svg")));
      }
    }
    QVERIFY(sawMd && sawCount);
    QCOMPARE(
      runner.executeAction(QStringLiteral("tx-count"), QStringLiteral("hello world\nsecond line")),
      QStringLiteral("4w · 23c · 2L")
    );

    // Custom action add & remove
    QVERIFY(cfg.addCustomAction(
      QStringLiteral("Reverse Text"),
      QStringLiteral("Rev"),
      QStringLiteral("shell"),
      QStringLiteral("printf '%s' \"$KPOP_TEXT\" | rev"),
      QString(),
      QStringLiteral("copy"),
      false
    ));
    QVERIFY(cfg.removeCustomAction(QStringLiteral("custom-reverse-text")));

    // Rules: Allow list + Exclusion list active together
    SelectionMonitor monitor(&cfg);
    monitor.updatePointerContext(10, 10, QStringLiteral("org.kde.kate"));
    QVERIFY(monitor.isWindowAllowed());
    QVERIFY(monitor.recentWindowClasses().contains(QStringLiteral("org.kde.kate")));

    QVERIFY(cfg.addAllowedWindowClass(QStringLiteral("org.kde.kate")));
    QVERIFY(monitor.isWindowAllowed());
    monitor.updatePointerContext(10, 10, QStringLiteral("firefox"));
    QVERIFY(!monitor.isWindowAllowed());

    // Exclusion overrides Allow list
    monitor.updatePointerContext(10, 10, QStringLiteral("org.kde.kate"));
    QVERIFY(cfg.addExcludedWindowClass(QStringLiteral("org.kde.kate")));
    QVERIFY(!monitor.isWindowAllowed());

    // Trigger modes: selection, copy, both, manual
    QVERIFY(monitor.acceptsTriggerMode(QClipboard::Selection));
    QVERIFY(!monitor.acceptsTriggerMode(QClipboard::Clipboard));

    QVERIFY(cfg.saveGeneralSettings(true, 140, 2, 4000, 6500, true, cfg.searchEngineUrl(), QStringLiteral("copy")));
    QVERIFY(!monitor.acceptsTriggerMode(QClipboard::Selection));
    QVERIFY(monitor.acceptsTriggerMode(QClipboard::Clipboard));

    QVERIFY(cfg.saveGeneralSettings(true, 140, 2, 4000, 6500, true, cfg.searchEngineUrl(), QStringLiteral("both")));
    QVERIFY(monitor.acceptsTriggerMode(QClipboard::Selection));
    QVERIFY(monitor.acceptsTriggerMode(QClipboard::Clipboard));

    QVERIFY(cfg.saveGeneralSettings(true, 140, 2, 4000, 6500, true, cfg.searchEngineUrl(), QStringLiteral("manual")));
    QVERIFY(!monitor.acceptsTriggerMode(QClipboard::Selection));
    QVERIFY(!monitor.acceptsTriggerMode(QClipboard::Clipboard));

    // Shortcut enable/disable + sequence persistence
    QVERIFY(cfg.saveShortcutSettings(false, QStringLiteral("Meta+Alt+K")));
    ConfigManager reloaded;
    QVERIFY(reloaded.loadFromFile(cfgPath));
    QCOMPARE(reloaded.shortcutEnabled(), false);
    QCOMPARE(reloaded.shortcutFallback(), QStringLiteral("Meta+Alt+K"));
    QCOMPARE(reloaded.triggerMode(), QStringLiteral("manual"));
  }

  void detectsMouseShakeWithSensitivityCooldownAndRules()
  {
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString cfgPath = tmp.filePath(QStringLiteral("extensions.json"));
    QVERIFY(QFile::copy(QStringLiteral(KPOP_SOURCE_DIR "/config/extensions.json"), cfgPath));

    ConfigManager cfg;
    cfg.setWritableConfigPath(cfgPath);
    QVERIFY(cfg.loadFromFile(cfgPath));

    QVERIFY(cfg.saveGeneralSettings(true, 140, 2, 4000, 6500, true, cfg.searchEngineUrl(), QStringLiteral("shake")));
    QVERIFY(cfg.saveShakeSettings(false, QStringLiteral("medium")));

    SelectionMonitor monitor(&cfg);
    monitor.setKlipperReader([]() { return QStringLiteral("shake test text"); });
    monitor.updatePointerContext(500, 500, QStringLiteral("org.kde.kate"));
    QVERIFY(monitor.isShakeEnabled());
    QVERIFY(!monitor.acceptsTriggerMode(QClipboard::Selection));
    QVERIFY(!monitor.acceptsTriggerMode(QClipboard::Clipboard));

    // Straight line movement must NOT trigger shake
    qint64 t = 10000;
    for (int i = 0; i < 10; ++i) {
      QVERIFY(!monitor.feedPointerSample(100 + i * 40, 200, t));
      t += 20;
    }

    // Rapid back-and-forth shake (4+ reversals of 60px within 450ms) triggers
    t = 20000;
    bool triggered = false;
    const int xs[] = {200, 260, 190, 260, 190, 260, 190};
    for (int x : xs) {
      if (monitor.feedPointerSample(x, 200, t)) {
        triggered = true;
      }
      t += 40;
    }
    QVERIFY(triggered);
    QVERIFY(monitor.visible());

    // Immediate second shake within 800ms cooldown must NOT trigger
    bool triggeredDuringCooldown = false;
    for (int x : xs) {
      if (monitor.feedPointerSample(x, 200, t)) {
        triggeredDuringCooldown = true;
      }
      t += 40;
    }
    QVERIFY(!triggeredDuringCooldown);

    // Excluded window suppresses shake even after cooldown
    monitor.updatePointerContext(500, 500, QStringLiteral("org.kde.konsole"));
    t += 1200;
    bool triggeredInExcluded = false;
    for (int x : xs) {
      if (monitor.feedPointerSample(x, 200, t)) {
        triggeredInExcluded = true;
      }
      t += 40;
    }
    QVERIFY(!triggeredInExcluded);

    // Low sensitivity ignores small 22px swings that high sensitivity accepts
    monitor.updatePointerContext(500, 500, QStringLiteral("org.kde.kate"));
    QVERIFY(cfg.saveShakeSettings(true, QStringLiteral("low")));
    t += 1200;
    const int smallXs[] = {200, 222, 200, 222, 200, 222};
    bool lowTriggered = false;
    for (int x : smallXs) {
      if (monitor.feedPointerSample(x, 200, t)) lowTriggered = true;
      t += 40;
    }
    QVERIFY(!lowTriggered);

    QVERIFY(cfg.saveShakeSettings(true, QStringLiteral("high")));
    t += 1200;
    bool highTriggered = false;
    for (int x : smallXs) {
      if (monitor.feedPointerSample(x, 200, t)) highTriggered = true;
      t += 40;
    }
    QVERIFY(highTriggered);
  }
};

QTEST_MAIN(TestKPopCore)
#include "test_kpop_core.moc"
