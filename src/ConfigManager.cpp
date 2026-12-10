#include "ConfigManager.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

ConfigManager::ConfigManager(QObject *parent)
  : QObject(parent)
{
  connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this](const QString &path) {
    loadFromFile(path);
    updateWatcher(path);
  });
  connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this]() {
    reload();
  });

  reload();
}

QString ConfigManager::resolveConfigPath() const
{
  const QString userConfig =
    QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)
    + QStringLiteral("/kpop/extensions.json");
  if (QFile::exists(userConfig)) {
    return userConfig;
  }

  const QString systemConfig = QStandardPaths::locate(
    QStandardPaths::GenericDataLocation,
    QStringLiteral("kpop/extensions.json")
  );
  return systemConfig;
}

bool ConfigManager::reload()
{
  const QString path = resolveConfigPath();
  if (path.isEmpty()) {
    return false;
  }
  const bool ok = loadFromFile(path);
  updateWatcher(path);
  return ok;
}

bool ConfigManager::loadFromFile(const QString &filePath)
{
  QFile file(filePath);
  if (!file.open(QIODevice::ReadOnly)) {
    return false;
  }

  QJsonParseError err{};
  const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
  if (err.error != QJsonParseError::NoError || !doc.isObject()) {
    return false;
  }

  const QJsonObject root = doc.object();
  KPopSettings next;

  if (root.contains(QStringLiteral("appName"))) {
    const QString name = root.value(QStringLiteral("appName")).toString().trimmed();
    if (!name.isEmpty()) {
      next.appName = name;
    }
  }

  if (root.contains(QStringLiteral("searchEngineUrl"))) {
    const QString url = root.value(QStringLiteral("searchEngineUrl")).toString().trimmed();
    if (!url.isEmpty()) {
      next.searchEngineUrl = url;
    }
  }

  const QJsonObject trigger = root.value(QStringLiteral("trigger")).toObject();
  if (!trigger.isEmpty()) {
    next.autoPopupEnabled = trigger.value(QStringLiteral("autoPopupEnabled")).toBool(next.autoPopupEnabled);
    next.debounceMs = qBound(0, trigger.value(QStringLiteral("debounceMs")).toInt(next.debounceMs), 5000);
    next.minChars = qBound(1, trigger.value(QStringLiteral("minChars")).toInt(next.minChars), 1000);
    next.maxChars = qBound(next.minChars, trigger.value(QStringLiteral("maxChars")).toInt(next.maxChars), 100000);
    next.dismissTimeoutMs = qBound(500, trigger.value(QStringLiteral("dismissTimeoutMs")).toInt(next.dismissTimeoutMs), 60000);
    next.klipperFallback = trigger.value(QStringLiteral("klipperFallback")).toBool(next.klipperFallback);
    const QString shortcut = trigger.value(QStringLiteral("shortcutFallback")).toString().trimmed();
    if (!shortcut.isEmpty()) {
      next.shortcutFallback = shortcut;
    }
  }

  const QJsonObject wayland = root.value(QStringLiteral("wayland")).toObject();
  if (!wayland.isEmpty()) {
    const QString layer = wayland.value(QStringLiteral("layerLevel")).toString().trimmed();
    if (layer == QStringLiteral("overlay") || layer == QStringLiteral("top")) {
      next.layerLevel = layer;
    }
    next.cursorOffsetY = qBound(0, wayland.value(QStringLiteral("cursorOffsetY")).toInt(next.cursorOffsetY), 200);
    const QString theme = wayland.value(QStringLiteral("popupTheme")).toString().trimmed();
    if (theme == QStringLiteral("system")
        || theme == QStringLiteral("breeze-dark")
        || theme == QStringLiteral("breeze-light")) {
      next.popupTheme = theme;
    }
    const QString backend = wayland.value(QStringLiteral("pasteBackend")).toString().trimmed();
    if (!backend.isEmpty()) {
      next.pasteBackend = backend;
    }
  }

  if (root.contains(QStringLiteral("excludedWindowClasses"))
      && root.value(QStringLiteral("excludedWindowClasses")).isArray()) {
    QStringList excluded;
    const QJsonArray arr = root.value(QStringLiteral("excludedWindowClasses")).toArray();
    for (const QJsonValue &val : arr) {
      const QString cls = val.toString().trimmed();
      if (!cls.isEmpty()) {
        excluded.append(cls);
      }
    }
    next.excludedWindowClasses = excluded;
  }

  QList<ExtensionEntry> nextActions;
  const QJsonArray actionsArr = root.value(QStringLiteral("actions")).toArray();
  for (const QJsonValue &val : actionsArr) {
    const QJsonObject obj = val.toObject();
    if (!obj.value(QStringLiteral("enabled")).toBool(true)) {
      continue;
    }
    ExtensionEntry entry;
    entry.id = obj.value(QStringLiteral("id")).toString();
    entry.name = obj.value(QStringLiteral("name")).toString();
    entry.shortLabel = obj.value(QStringLiteral("shortLabel")).toString();
    entry.category = obj.value(QStringLiteral("category")).toString();
    entry.enabled = true;
    entry.iconKey = obj.value(QStringLiteral("iconKey")).toString();
    entry.matchRegex = obj.value(QStringLiteral("matchRegex")).toString();
    entry.executionKind = obj.value(QStringLiteral("executionKind")).toString();
    entry.payload = obj.value(QStringLiteral("payload")).toString();
    entry.outputBehavior = obj.value(QStringLiteral("outputBehavior")).toString();
    if (!entry.id.isEmpty()) {
      nextActions.append(entry);
    }
  }

  m_settings = next;
  m_extensions = nextActions;
  m_activeConfigPath = filePath;
  Q_EMIT configReloaded();
  return true;
}

void ConfigManager::updateWatcher(const QString &filePath)
{
  if (!m_watcher.files().isEmpty()) {
    m_watcher.removePaths(m_watcher.files());
  }
  if (!m_watcher.directories().isEmpty()) {
    m_watcher.removePaths(m_watcher.directories());
  }

  const QFileInfo info(filePath);
  if (info.exists()) {
    m_watcher.addPath(info.absoluteFilePath());
  }
  const QString dirPath = info.absolutePath();
  if (QDir(dirPath).exists()) {
    m_watcher.addPath(dirPath);
  }
}
