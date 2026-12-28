#pragma once

#include <QFileSystemWatcher>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

struct ExtensionEntry {
  QString id;
  QString name;
  QString shortLabel;
  QString category;
  bool enabled = true;
  bool iconOnly = false;
  QString iconKey;
  QString matchRegex;
  QString executionKind;
  QString payload;
  QString outputBehavior;
  QString sourceFilePath;
};

struct KPopSettings {
  QString appName = QStringLiteral("KPop");
  bool autoPopupEnabled = true;
  QString triggerMode = QStringLiteral("selection");
  bool shakeToTrigger = false;
  QString shakeSensitivity = QStringLiteral("medium");
  int debounceMs = 140;
  int minChars = 2;
  int maxChars = 4000;
  bool shortcutEnabled = true;
  QString shortcutFallback = QStringLiteral("Meta+Shift+Space");
  int dismissTimeoutMs = 6500;
  bool klipperFallback = true;
  QString layerLevel = QStringLiteral("overlay");
  int cursorOffsetY = 16;
  QString popupTheme = QStringLiteral("system");
  QString customBgColor = QStringLiteral("#1B1E20");
  QString customBorderColor = QStringLiteral("#31363B");
  QString customTextColor = QStringLiteral("#EFF0F1");
  QString customHoverColor = QStringLiteral("#1D99F3");
  QString pasteBackend = QStringLiteral("libei");
  QString searchEngineUrl = QStringLiteral("https://duckduckgo.com/?q={{QUERY}}");
  QStringList allowedWindowClasses;
  QStringList excludedWindowClasses = {
    QStringLiteral("org.keepassxc.KeePassXC"),
    QStringLiteral("org.kde.konsole"),
    QStringLiteral("com.bitwarden.desktop"),
  };
};

class ConfigManager : public QObject
{
  Q_OBJECT
  Q_PROPERTY(bool autoPopupEnabled READ autoPopupEnabled NOTIFY configReloaded)
  Q_PROPERTY(QString triggerMode READ triggerMode NOTIFY configReloaded)
  Q_PROPERTY(bool shakeToTrigger READ shakeToTrigger NOTIFY configReloaded)
  Q_PROPERTY(QString shakeSensitivity READ shakeSensitivity NOTIFY configReloaded)
  Q_PROPERTY(int debounceMs READ debounceMs NOTIFY configReloaded)
  Q_PROPERTY(int minChars READ minChars NOTIFY configReloaded)
  Q_PROPERTY(int maxChars READ maxChars NOTIFY configReloaded)
  Q_PROPERTY(int dismissTimeoutMs READ dismissTimeoutMs NOTIFY configReloaded)
  Q_PROPERTY(bool klipperFallback READ klipperFallback NOTIFY configReloaded)
  Q_PROPERTY(bool shortcutEnabled READ shortcutEnabled NOTIFY configReloaded)
  Q_PROPERTY(QString shortcutFallback READ shortcutFallback NOTIFY configReloaded)
  Q_PROPERTY(QString popupTheme READ popupTheme NOTIFY configReloaded)
  Q_PROPERTY(QString customBgColor READ customBgColor NOTIFY configReloaded)
  Q_PROPERTY(QString customBorderColor READ customBorderColor NOTIFY configReloaded)
  Q_PROPERTY(QString customTextColor READ customTextColor NOTIFY configReloaded)
  Q_PROPERTY(QString customHoverColor READ customHoverColor NOTIFY configReloaded)
  Q_PROPERTY(QString layerLevel READ layerLevel NOTIFY configReloaded)
  Q_PROPERTY(int cursorOffsetY READ cursorOffsetY NOTIFY configReloaded)
  Q_PROPERTY(QString pasteBackend READ pasteBackend NOTIFY configReloaded)
  Q_PROPERTY(QString searchEngineUrl READ searchEngineUrl NOTIFY configReloaded)
  Q_PROPERTY(QStringList allowedWindowClasses READ allowedWindowClasses NOTIFY configReloaded)
  Q_PROPERTY(QStringList excludedWindowClasses READ excludedWindowClasses NOTIFY configReloaded)
  Q_PROPERTY(QVariantList allActionsModel READ allActionsModel NOTIFY configReloaded)
  Q_PROPERTY(QVariantList installedAppsModel READ installedAppsModel CONSTANT)
  Q_PROPERTY(QString customActionsDir READ customActionsDir NOTIFY configReloaded)
  Q_PROPERTY(bool autostartEnabled READ autostartEnabled NOTIFY autostartChanged)

public:
  explicit ConfigManager(bool syncKWinOnInit = true, QObject *parent = nullptr);

  const KPopSettings &settings() const { return m_settings; }
  const QList<ExtensionEntry> &extensions() const { return m_enabledExtensions; }

  bool autoPopupEnabled() const { return m_settings.autoPopupEnabled; }
  QString triggerMode() const { return m_settings.triggerMode; }
  bool shakeToTrigger() const { return m_settings.shakeToTrigger; }
  QString shakeSensitivity() const { return m_settings.shakeSensitivity; }
  int debounceMs() const { return m_settings.debounceMs; }
  int minChars() const { return m_settings.minChars; }
  int maxChars() const { return m_settings.maxChars; }
  int dismissTimeoutMs() const { return m_settings.dismissTimeoutMs; }
  bool klipperFallback() const { return m_settings.klipperFallback; }
  bool shortcutEnabled() const { return m_settings.shortcutEnabled; }
  QString shortcutFallback() const { return m_settings.shortcutFallback; }
  QString popupTheme() const { return m_settings.popupTheme; }
  QString customBgColor() const { return m_settings.customBgColor; }
  QString customBorderColor() const { return m_settings.customBorderColor; }
  QString customTextColor() const { return m_settings.customTextColor; }
  QString customHoverColor() const { return m_settings.customHoverColor; }
  QString layerLevel() const { return m_settings.layerLevel; }
  int cursorOffsetY() const { return m_settings.cursorOffsetY; }
  QString pasteBackend() const { return m_settings.pasteBackend; }
  QString searchEngineUrl() const { return m_settings.searchEngineUrl; }
  QStringList allowedWindowClasses() const { return m_settings.allowedWindowClasses; }
  QStringList excludedWindowClasses() const { return m_settings.excludedWindowClasses; }
  QVariantList allActionsModel() const;
  QVariantList installedAppsModel() const;
  QString customActionsDir() const { return defaultUserActionsDir(); }
  bool autostartEnabled() const { return m_autostartEnabled; }

  Q_INVOKABLE bool reload();
  bool loadFromFile(const QString &filePath);
  bool save();

  Q_INVOKABLE bool setAutoPopupEnabled(bool enabled);
  Q_INVOKABLE bool saveGeneralSettings(
    bool autoPopup,
    int debounceMs,
    int minChars,
    int maxChars,
    int dismissTimeoutMs,
    bool klipperFallback,
    const QString &searchEngineUrl,
    const QString &triggerMode = QString()
  );
  Q_INVOKABLE bool saveShortcutSettings(bool enabled, const QString &sequence);
  Q_INVOKABLE bool saveShakeSettings(bool shakeToTrigger, const QString &sensitivity);
  Q_INVOKABLE bool saveWaylandSettings(
    const QString &layerLevel,
    int cursorOffsetY,
    const QString &popupTheme,
    const QString &pasteBackend
  );
  Q_INVOKABLE bool saveCustomColors(
    const QString &bg,
    const QString &border,
    const QString &text,
    const QString &hover
  );
  Q_INVOKABLE bool resetCustomColors();
  Q_INVOKABLE bool addExcludedWindowClass(const QString &windowClass);
  Q_INVOKABLE bool removeExcludedWindowClass(const QString &windowClass);
  Q_INVOKABLE bool addAllowedWindowClass(const QString &windowClass);
  Q_INVOKABLE bool removeAllowedWindowClass(const QString &windowClass);
  Q_INVOKABLE bool setActionEnabled(const QString &actionId, bool enabled);
  Q_INVOKABLE bool setActionIconOnly(const QString &actionId, bool iconOnly);
  Q_INVOKABLE bool moveAction(const QString &actionId, int delta);
  Q_INVOKABLE bool addCustomAction(
    const QString &name,
    const QString &shortLabel,
    const QString &executionKind,
    const QString &payload,
    const QString &matchRegex,
    const QString &outputBehavior,
    bool iconOnly,
    const QString &iconKey = QString()
  );
  Q_INVOKABLE bool updateCustomAction(
    const QString &actionId,
    const QString &name,
    const QString &shortLabel,
    const QString &executionKind,
    const QString &payload,
    const QString &matchRegex,
    const QString &outputBehavior,
    bool iconOnly,
    const QString &iconKey = QString()
  );
  Q_INVOKABLE bool removeCustomAction(const QString &actionId);
  Q_INVOKABLE bool openCustomActionsFolder();
  Q_INVOKABLE bool setAutostartEnabled(bool enabled);
  Q_INVOKABLE void refreshAutostartState();
  Q_INVOKABLE QString pasteBackendStatus(const QString &backend) const;

Q_SIGNALS:
  void configReloaded();
  void autostartChanged();

private:
  static bool defaultIconOnlyForId(const QString &id);
  static QList<ExtensionEntry> defaultCustomExamples();
  static QList<ExtensionEntry> defaultV3BuiltinActions();
  static QJsonObject extensionToJson(const ExtensionEntry &entry);
  static bool parseActionObject(
    const QJsonObject &obj,
    ExtensionEntry &out,
    int schemaVersion,
    const QString &fallbackId = QString()
  );
  static QVariantList scanInstalledApps();
  void rebuildEnabledList();
  void syncCustomActionOrderFromExtensions();
  void updateWatcher(const QString &filePath);
  void syncKWinBridgeConfig(bool forceReloadScript = false) const;
  QString defaultUserConfigPath() const;
  QString defaultUserActionsDir() const;
  QString autostartFilePath() const;
  QStringList systemActionsDirs(const QString &configFilePath) const;
  QString resolveConfigPath() const;
  bool writeCustomActionFile(ExtensionEntry &entry);
  QList<ExtensionEntry> loadCustomActionsFromDir(const QString &dirPath) const;
  void seedUserActionsDirIfMissing(const QString &configFilePath);

  KPopSettings m_settings;
  QList<ExtensionEntry> m_allExtensions;
  QList<ExtensionEntry> m_enabledExtensions;
  QStringList m_customActionOrder;
  mutable QVariantList m_installedAppsCache;
  mutable bool m_installedAppsScanned = false;
  QString m_activeConfigPath;
  bool m_autostartEnabled = false;
  bool m_saving = false;
  QFileSystemWatcher m_watcher;
};
