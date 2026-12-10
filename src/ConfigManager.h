#pragma once

#include <QFileSystemWatcher>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

struct ExtensionEntry {
  QString id;
  QString name;
  QString shortLabel;
  QString category;
  bool enabled = true;
  QString iconKey;
  QString matchRegex;
  QString executionKind;
  QString payload;
  QString outputBehavior;
};

struct KPopSettings {
  QString appName = QStringLiteral("KPop");
  bool autoPopupEnabled = true;
  int debounceMs = 140;
  int minChars = 2;
  int maxChars = 4000;
  QString shortcutFallback = QStringLiteral("Meta+Shift+Space");
  int dismissTimeoutMs = 6500;
  bool klipperFallback = true;
  QString layerLevel = QStringLiteral("overlay");
  int cursorOffsetY = 16;
  QString popupTheme = QStringLiteral("system");
  QString pasteBackend = QStringLiteral("libei");
  QString searchEngineUrl = QStringLiteral("https://duckduckgo.com/?q={{QUERY}}");
  QStringList excludedWindowClasses = {
    QStringLiteral("org.keepassxc.KeePassXC"),
    QStringLiteral("org.kde.konsole"),
    QStringLiteral("com.bitwarden.desktop"),
  };
};

class ConfigManager : public QObject
{
  Q_OBJECT
  Q_PROPERTY(QString popupTheme READ popupTheme NOTIFY configReloaded)
  Q_PROPERTY(QString layerLevel READ layerLevel NOTIFY configReloaded)
  Q_PROPERTY(int cursorOffsetY READ cursorOffsetY NOTIFY configReloaded)
  Q_PROPERTY(QString activeConfigPath READ activeConfigPath NOTIFY configReloaded)

public:
  explicit ConfigManager(QObject *parent = nullptr);

  const KPopSettings &settings() const { return m_settings; }
  const QList<ExtensionEntry> &extensions() const { return m_extensions; }

  QString popupTheme() const { return m_settings.popupTheme; }
  QString layerLevel() const { return m_settings.layerLevel; }
  int cursorOffsetY() const { return m_settings.cursorOffsetY; }
  QString activeConfigPath() const { return m_activeConfigPath; }

  Q_INVOKABLE bool reload();
  bool loadFromFile(const QString &filePath);

Q_SIGNALS:
  void configReloaded();

private:
  void updateWatcher(const QString &filePath);
  QString resolveConfigPath() const;

  KPopSettings m_settings;
  QList<ExtensionEntry> m_extensions;
  QString m_activeConfigPath;
  QFileSystemWatcher m_watcher;
};
