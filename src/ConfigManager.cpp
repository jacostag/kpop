#include "ConfigManager.h"
#include "ActionRunner.h"

#include <algorithm>

#include <KConfigGroup>
#include <KSharedConfig>
#include <kconfig_version.h>

#include <QColor>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QTextStream>
#include <QUrl>

namespace {
constexpr int kCurrentSchemaVersion = 4;

bool isValidTriggerMode(const QString &mode)
{
  return mode == QStringLiteral("selection")
    || mode == QStringLiteral("copy")
    || mode == QStringLiteral("both")
    || mode == QStringLiteral("shake")
    || mode == QStringLiteral("manual");
}

bool isValidShakeSensitivity(const QString &sens)
{
  return sens == QStringLiteral("low")
    || sens == QStringLiteral("medium")
    || sens == QStringLiteral("high");
}
}

ConfigManager::ConfigManager(bool syncKWinOnInit, QObject *parent)
  : QObject(parent)
{
  connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this]() {
    if (m_saving) {
      return;
    }
    reload();
  });
  connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this]() {
    if (m_saving) {
      return;
    }
    reload();
  });

  reload();
  if (syncKWinOnInit) {
    syncKWinBridgeConfig(true);
  }
  refreshAutostartState();
}

void ConfigManager::syncKWinBridgeConfig(bool forceReloadScript) const
{
  auto kwinCfg = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
  KConfigGroup plugins = kwinCfg->group(QStringLiteral("Plugins"));
  plugins.writeEntry(QStringLiteral("kwin-kpop-cursor-bridgeEnabled"), true);

  const bool shakeEnabled = m_settings.autoPopupEnabled
    && (m_settings.triggerMode == QStringLiteral("shake") || m_settings.shakeToTrigger);

  int reversals = 4;
  int windowMs = 450;
  int minDistancePx = 28;
  int cooldownMs = 800;
  if (m_settings.shakeSensitivity == QStringLiteral("high")) {
    reversals = 3;
    windowMs = 500;
    minDistancePx = 18;
    cooldownMs = 700;
  } else if (m_settings.shakeSensitivity == QStringLiteral("low")) {
    reversals = 5;
    windowMs = 420;
    minDistancePx = 42;
    cooldownMs = 900;
  }

  KConfigGroup scriptCfg = kwinCfg->group(QStringLiteral("Script-kwin-kpop-cursor-bridge"));
  scriptCfg.writeEntry(QStringLiteral("shakeEnabled"), shakeEnabled);
  scriptCfg.writeEntry(QStringLiteral("reversals"), reversals);
  scriptCfg.writeEntry(QStringLiteral("windowMs"), windowMs);
  scriptCfg.writeEntry(QStringLiteral("minDistancePx"), minDistancePx);
  scriptCfg.writeEntry(QStringLiteral("cooldownMs"), cooldownMs);
#if KCONFIG_VERSION >= QT_VERSION_CHECK(6, 33, 0)
  kwinCfg->syncNow();
#else
  kwinCfg->sync();
#endif

  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.isConnected()) {
    return;
  }

  if (forceReloadScript) {
    QDBusMessage unloadMsg = QDBusMessage::createMethodCall(
      QStringLiteral("org.kde.KWin"),
      QStringLiteral("/Scripting"),
      QStringLiteral("org.kde.kwin.Scripting"),
      QStringLiteral("unloadScript")
    );
    unloadMsg << QStringLiteral("kwin-kpop-cursor-bridge");
    bus.call(unloadMsg, QDBus::Block, 500);
  }

  QDBusMessage msg = QDBusMessage::createMethodCall(
    QStringLiteral("org.kde.KWin"),
    QStringLiteral("/KWin"),
    QStringLiteral("org.kde.KWin"),
    QStringLiteral("reconfigure")
  );
  bus.call(msg, QDBus::Block, 500);

  QDBusMessage startMsg = QDBusMessage::createMethodCall(
    QStringLiteral("org.kde.KWin"),
    QStringLiteral("/Scripting"),
    QStringLiteral("org.kde.kwin.Scripting"),
    QStringLiteral("start")
  );
  bus.asyncCall(startMsg);
}

bool ConfigManager::defaultIconOnlyForId(const QString &id)
{
  return id == QStringLiteral("core-copy")
    || id == QStringLiteral("core-cut")
    || id == QStringLiteral("core-paste")
    || id == QStringLiteral("tx-markdown")
    || id == QStringLiteral("tx-count");
}

QList<ExtensionEntry> ConfigManager::defaultCustomExamples()
{
  return {
    ExtensionEntry{
      QStringLiteral("custom-arch-wiki"),
      QStringLiteral("Arch Wiki Search"),
      QStringLiteral("ArchWiki"),
      QStringLiteral("custom"),
      false,
      false,
      QStringLiteral("search"),
      QString(),
      QStringLiteral("url"),
      QStringLiteral("https://wiki.archlinux.org/index.php?search={{QUERY}}"),
      QStringLiteral("open"),
      QString(),
    },
    ExtensionEntry{
      QStringLiteral("custom-sort-lines"),
      QStringLiteral("Sort Unique Lines"),
      QStringLiteral("Sort"),
      QStringLiteral("custom"),
      false,
      false,
      QStringLiteral("filter"),
      QStringLiteral("[\\s\\S]*\\n[\\s\\S]*"),
      QStringLiteral("shell"),
      QStringLiteral("printf '%s\\n' \"$KPOP_TEXT\" | sort -u"),
      QStringLiteral("replace"),
      QString(),
    },
    ExtensionEntry{
      QStringLiteral("custom-base64-decode"),
      QStringLiteral("Base64 Decode"),
      QStringLiteral("B64 Dec"),
      QStringLiteral("custom"),
      false,
      false,
      QStringLiteral("code"),
      QStringLiteral("^[A-Za-z0-9+/]{8,}={0,2}$"),
      QStringLiteral("shell"),
      QStringLiteral("printf '%s' \"$KPOP_TEXT\" | base64 -d"),
      QStringLiteral("copy"),
      QString(),
    },
  };
}

QList<ExtensionEntry> ConfigManager::defaultV3BuiltinActions()
{
  return {
    ExtensionEntry{
      QStringLiteral("detect-timestamp"),
      QStringLiteral("Unix Timestamp → Date"),
      QStringLiteral("Timestamp"),
      QStringLiteral("detector"),
      true,
      false,
      QStringLiteral("clock"),
      QStringLiteral("^1[0-9]{9}([0-9]{3})?$"),
      QStringLiteral("detector_timestamp"),
      QStringLiteral("iso"),
      QStringLiteral("notify"),
      QString(),
    },
    ExtensionEntry{
      QStringLiteral("tx-json-minify"),
      QStringLiteral("Minify JSON"),
      QStringLiteral("Minify JSON"),
      QStringLiteral("transform"),
      true,
      false,
      QStringLiteral("braces"),
      QStringLiteral("^\\s*[\\{\\[][\\s\\S]*[\\}\\]]\\s*$"),
      QStringLiteral("transform"),
      QStringLiteral("json_minify"),
      QStringLiteral("replace"),
      QString(),
    },
    ExtensionEntry{
      QStringLiteral("tx-url-decode"),
      QStringLiteral("URL Decode"),
      QStringLiteral("URL Dec"),
      QStringLiteral("transform"),
      true,
      false,
      QStringLiteral("link"),
      QStringLiteral("%[0-9A-Fa-f]{2}"),
      QStringLiteral("transform"),
      QStringLiteral("url_decode"),
      QStringLiteral("replace"),
      QString(),
    },
    ExtensionEntry{
      QStringLiteral("tx-url-encode"),
      QStringLiteral("URL Encode"),
      QStringLiteral("URL Enc"),
      QStringLiteral("transform"),
      false,
      false,
      QStringLiteral("link"),
      QString(),
      QStringLiteral("transform"),
      QStringLiteral("url_encode"),
      QStringLiteral("replace"),
      QString(),
    },
  };
}

QString ConfigManager::defaultUserConfigPath() const
{
  return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)
    + QStringLiteral("/kpop/extensions.json");
}

QString ConfigManager::defaultUserActionsDir() const
{
  return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)
    + QStringLiteral("/kpop/actions");
}

QStringList ConfigManager::systemActionsDirs(const QString &configFilePath) const
{
  QStringList dirs;
  if (!configFilePath.isEmpty()) {
    const QString sibling = QFileInfo(configFilePath).absolutePath() + QStringLiteral("/actions");
    if (QDir(sibling).exists()) {
      dirs.append(sibling);
    }
  }
  const QStringList systemDirs = QStandardPaths::locateAll(
    QStandardPaths::GenericDataLocation,
    QStringLiteral("kpop/actions"),
    QStandardPaths::LocateDirectory
  );
  for (const QString &d : systemDirs) {
    if (!dirs.contains(d)) {
      dirs.append(d);
    }
  }
  return dirs;
}

QJsonObject ConfigManager::extensionToJson(const ExtensionEntry &entry)
{
  QJsonObject obj;
  obj.insert(QStringLiteral("id"), entry.id);
  obj.insert(QStringLiteral("name"), entry.name);
  obj.insert(QStringLiteral("shortLabel"), entry.shortLabel);
  obj.insert(QStringLiteral("category"), entry.category);
  obj.insert(QStringLiteral("enabled"), entry.enabled);
  obj.insert(QStringLiteral("iconOnly"), entry.iconOnly);
  obj.insert(QStringLiteral("iconKey"), entry.iconKey);
  obj.insert(QStringLiteral("matchRegex"), entry.matchRegex);
  obj.insert(QStringLiteral("executionKind"), entry.executionKind);
  obj.insert(QStringLiteral("payload"), entry.payload);
  obj.insert(QStringLiteral("outputBehavior"), entry.outputBehavior);
  return obj;
}

bool ConfigManager::parseActionObject(
  const QJsonObject &obj,
  ExtensionEntry &out,
  int schemaVersion,
  const QString &fallbackId
)
{
  QString id = obj.value(QStringLiteral("id")).toString().trimmed();
  if (id.isEmpty()) {
    id = fallbackId.trimmed();
  }
  if (id.isEmpty() || id == QStringLiteral("custom-klipper")) {
    return false;
  }

  out = ExtensionEntry{};
  out.id = id;
  out.name = obj.value(QStringLiteral("name")).toString();
  if (out.name.trimmed().isEmpty()) {
    out.name = id;
  }
  out.shortLabel = obj.value(QStringLiteral("shortLabel")).toString();
  if (out.shortLabel.trimmed().isEmpty()) {
    out.shortLabel = out.name;
  }
  out.category = obj.value(QStringLiteral("category")).toString().trimmed();
  out.enabled = obj.value(QStringLiteral("enabled")).toBool(true);
  out.iconOnly = obj.contains(QStringLiteral("iconOnly"))
    ? obj.value(QStringLiteral("iconOnly")).toBool(false)
    : defaultIconOnlyForId(out.id);
  if (schemaVersion < 2
      && (out.id == QStringLiteral("tx-markdown") || out.id == QStringLiteral("tx-count"))) {
    out.iconOnly = true;
  }
  out.iconKey = obj.value(QStringLiteral("iconKey")).toString();
  out.matchRegex = obj.value(QStringLiteral("matchRegex")).toString();
  out.executionKind = obj.value(QStringLiteral("executionKind")).toString();
  out.payload = obj.value(QStringLiteral("payload")).toString();
  out.outputBehavior = obj.value(QStringLiteral("outputBehavior")).toString();
  return true;
}

bool ConfigManager::writeCustomActionFile(ExtensionEntry &entry)
{
  const QString actionsDir = defaultUserActionsDir();
  QDir().mkpath(actionsDir);

  if (entry.sourceFilePath.isEmpty()) {
    entry.sourceFilePath = actionsDir + QLatin1Char('/') + entry.id + QStringLiteral(".json");
  }
  entry.category = QStringLiteral("custom");

  const bool prevSaving = m_saving;
  m_saving = true;
  QSaveFile out(entry.sourceFilePath);
  bool ok = false;
  if (out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    out.write(QJsonDocument(extensionToJson(entry)).toJson(QJsonDocument::Indented));
    ok = out.commit();
  }
  m_saving = prevSaving;
  return ok;
}

QList<ExtensionEntry> ConfigManager::loadCustomActionsFromDir(const QString &dirPath) const
{
  QList<ExtensionEntry> loaded;
  QDir dir(dirPath);
  if (!dir.exists()) {
    return loaded;
  }

  const QFileInfoList files = dir.entryInfoList(
    {QStringLiteral("*.json")},
    QDir::Files | QDir::Readable,
    QDir::Name | QDir::IgnoreCase
  );

  QSet<QString> seenIds;
  for (const QFileInfo &fi : files) {
    QFile f(fi.absoluteFilePath());
    if (!f.open(QIODevice::ReadOnly)) {
      continue;
    }
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
      continue;
    }

    QString fallbackId = fi.completeBaseName().toLower();
    fallbackId.replace(QRegularExpression(QStringLiteral("[^a-z0-9-]+")), QStringLiteral("-"));
    fallbackId.remove(QRegularExpression(QStringLiteral("^-+|-+$")));
    if (!fallbackId.isEmpty() && !fallbackId.startsWith(QStringLiteral("custom-"))) {
      fallbackId.prepend(QStringLiteral("custom-"));
    }

    ExtensionEntry entry;
    if (!parseActionObject(doc.object(), entry, kCurrentSchemaVersion, fallbackId)) {
      continue;
    }
    entry.category = QStringLiteral("custom");
    if (entry.executionKind.isEmpty()) {
      entry.executionKind = QStringLiteral("shell");
    }
    if (entry.iconKey.isEmpty()) {
      entry.iconKey = (entry.executionKind == QStringLiteral("url"))
        ? QStringLiteral("globe")
        : QStringLiteral("command");
    }
    if (entry.outputBehavior.isEmpty()) {
      entry.outputBehavior = (entry.executionKind == QStringLiteral("url"))
        ? QStringLiteral("open")
        : QStringLiteral("copy");
    }
    if (seenIds.contains(entry.id)) {
      continue;
    }
    entry.sourceFilePath = fi.absoluteFilePath();
    seenIds.insert(entry.id);
    loaded.append(entry);
  }
  return loaded;
}

void ConfigManager::seedUserActionsDirIfMissing(const QString &configFilePath)
{
  const QString userActionsDir = defaultUserActionsDir();
  if (QDir(userActionsDir).exists()) {
    return;
  }

  const bool prevSaving = m_saving;
  m_saving = true;
  QDir().mkpath(userActionsDir);

  bool copiedAny = false;
  for (const QString &srcDirPath : systemActionsDirs(configFilePath)) {
    QDir srcDir(srcDirPath);
    const QFileInfoList files = srcDir.entryInfoList(
      {QStringLiteral("*.json")},
      QDir::Files | QDir::Readable
    );
    for (const QFileInfo &fi : files) {
      const QString dest = userActionsDir + QLatin1Char('/') + fi.fileName();
      if (!QFile::exists(dest) && QFile::copy(fi.absoluteFilePath(), dest)) {
        copiedAny = true;
      }
    }
    if (copiedAny) {
      break;
    }
  }

  if (!copiedAny) {
    for (ExtensionEntry ex : defaultCustomExamples()) {
      writeCustomActionFile(ex);
    }
  }
  m_saving = prevSaving;
}

QString ConfigManager::resolveConfigPath() const
{
  const QString userConfig = defaultUserConfigPath();
  if (QFile::exists(userConfig)) {
    return userConfig;
  }

  return QStandardPaths::locate(
    QStandardPaths::GenericDataLocation,
    QStringLiteral("kpop/extensions.json")
  );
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
  const int schemaVersion = root.value(QStringLiteral("schemaVersion")).toInt(1);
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
    const QString mode = trigger.value(QStringLiteral("triggerMode")).toString().trimmed();
    if (isValidTriggerMode(mode)) {
      next.triggerMode = mode;
    }
    next.shakeToTrigger = trigger.value(QStringLiteral("shakeToTrigger")).toBool(next.shakeToTrigger);
    const QString sens = trigger.value(QStringLiteral("shakeSensitivity")).toString().trimmed();
    if (isValidShakeSensitivity(sens)) {
      next.shakeSensitivity = sens;
    }
    next.debounceMs = qBound(0, trigger.value(QStringLiteral("debounceMs")).toInt(next.debounceMs), 5000);
    next.minChars = qBound(1, trigger.value(QStringLiteral("minChars")).toInt(next.minChars), 1000);
    next.maxChars = qBound(next.minChars, trigger.value(QStringLiteral("maxChars")).toInt(next.maxChars), 100000);
    const int rawDismiss = trigger.value(QStringLiteral("dismissTimeoutMs")).toInt(next.dismissTimeoutMs);
    next.dismissTimeoutMs = (rawDismiss <= 0) ? 0 : qBound(500, rawDismiss, 60000);
    next.klipperFallback = trigger.value(QStringLiteral("klipperFallback")).toBool(next.klipperFallback);
    next.shortcutEnabled = trigger.value(QStringLiteral("shortcutEnabled")).toBool(next.shortcutEnabled);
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
        || theme == QStringLiteral("breeze-light")
        || theme == QStringLiteral("custom")) {
      next.popupTheme = theme;
    }
    const QJsonObject colors = wayland.value(QStringLiteral("customColors")).toObject();
    if (!colors.isEmpty()) {
      auto readColor = [&colors](const QString &key, const QString &fallback) {
        const QString val = colors.value(key).toString().trimmed();
        return QColor::isValidColorName(val) ? QColor(val).name(QColor::HexRgb).toUpper() : fallback;
      };
      next.customBgColor = readColor(QStringLiteral("background"), next.customBgColor);
      next.customBorderColor = readColor(QStringLiteral("border"), next.customBorderColor);
      next.customTextColor = readColor(QStringLiteral("text"), next.customTextColor);
      next.customHoverColor = readColor(QStringLiteral("hoverAccent"), next.customHoverColor);
    }
    const QString backend = wayland.value(QStringLiteral("pasteBackend")).toString().trimmed();
    if (!backend.isEmpty()) {
      next.pasteBackend = backend;
    }
  }

  if (root.contains(QStringLiteral("allowedWindowClasses"))
      && root.value(QStringLiteral("allowedWindowClasses")).isArray()) {
    QStringList allowed;
    const QJsonArray arr = root.value(QStringLiteral("allowedWindowClasses")).toArray();
    for (const QJsonValue &val : arr) {
      const QString cls = val.toString().trimmed();
      if (!cls.isEmpty()) {
        allowed.append(cls);
      }
    }
    next.allowedWindowClasses = allowed;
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

  QStringList customOrder;
  if (root.contains(QStringLiteral("customActionOrder"))
      && root.value(QStringLiteral("customActionOrder")).isArray()) {
    const QJsonArray arr = root.value(QStringLiteral("customActionOrder")).toArray();
    for (const QJsonValue &val : arr) {
      const QString id = val.toString().trimmed();
      if (!id.isEmpty() && !customOrder.contains(id)) {
        customOrder.append(id);
      }
    }
  }

  QList<ExtensionEntry> nextBuiltins;
  QList<ExtensionEntry> legacyInlineCustom;
  QSet<QString> seenIds;
  const QJsonArray actionsArr = root.value(QStringLiteral("actions")).toArray();
  for (const QJsonValue &val : actionsArr) {
    ExtensionEntry entry;
    if (!parseActionObject(val.toObject(), entry, schemaVersion)) {
      continue;
    }
    if (seenIds.contains(entry.id)) {
      continue;
    }
    seenIds.insert(entry.id);
    if (entry.category == QStringLiteral("custom")) {
      legacyInlineCustom.append(entry);
      if (!customOrder.contains(entry.id)) {
        customOrder.append(entry.id);
      }
    } else {
      nextBuiltins.append(entry);
    }
  }

  // On v1 -> v2 migration, append the 3 prefilled disabled custom examples if missing
  if (schemaVersion < 2 && (nextBuiltins.size() + legacyInlineCustom.size()) > 1) {
    for (const ExtensionEntry &ex : defaultCustomExamples()) {
      if (!seenIds.contains(ex.id)) {
        legacyInlineCustom.append(ex);
        seenIds.insert(ex.id);
        if (!customOrder.contains(ex.id)) {
          customOrder.append(ex.id);
        }
      }
    }
  }

  // On v2 -> v3 migration, append new built-in detectors/transforms if missing
  if (schemaVersion < 3 && (nextBuiltins.size() + legacyInlineCustom.size()) > 1) {
    for (const ExtensionEntry &ex : defaultV3BuiltinActions()) {
      if (!seenIds.contains(ex.id)) {
        nextBuiltins.append(ex);
        seenIds.insert(ex.id);
      }
    }
  }

  // v4 per-file custom actions: migrate any inline custom actions to ~/.config/kpop/actions/<id>.json
  const QString userConfigPath = defaultUserConfigPath();
  const QString userActionsDir = defaultUserActionsDir();
  const bool loadingUserConfig = (filePath == userConfigPath)
    || (!QFileInfo(userConfigPath).canonicalFilePath().isEmpty()
        && QFileInfo(filePath).canonicalFilePath() == QFileInfo(userConfigPath).canonicalFilePath());

  bool migratedInlineCustom = false;
  if (!legacyInlineCustom.isEmpty()) {
    const bool prevSaving = m_saving;
    m_saving = true;
    QDir().mkpath(userActionsDir);
    for (ExtensionEntry entry : legacyInlineCustom) {
      entry.sourceFilePath = userActionsDir + QLatin1Char('/') + entry.id + QStringLiteral(".json");
      if (!QFile::exists(entry.sourceFilePath)) {
        writeCustomActionFile(entry);
      }
    }
    m_saving = prevSaving;
    migratedInlineCustom = loadingUserConfig;
  } else {
    seedUserActionsDirIfMissing(filePath);
  }

  QList<ExtensionEntry> loadedCustom = loadCustomActionsFromDir(userActionsDir);
  if (loadedCustom.isEmpty() && !QDir(userActionsDir).exists()) {
    for (const QString &sysDir : systemActionsDirs(filePath)) {
      loadedCustom = loadCustomActionsFromDir(sysDir);
      if (!loadedCustom.isEmpty()) {
        break;
      }
    }
  }

  std::sort(loadedCustom.begin(), loadedCustom.end(), [&customOrder](const ExtensionEntry &a, const ExtensionEntry &b) {
    const qsizetype idxA = customOrder.indexOf(a.id);
    const qsizetype idxB = customOrder.indexOf(b.id);
    if (idxA >= 0 && idxB >= 0) {
      return idxA < idxB;
    }
    if (idxA >= 0) {
      return true;
    }
    if (idxB >= 0) {
      return false;
    }
    return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
  });

  QList<ExtensionEntry> nextAll = nextBuiltins;
  QStringList nextCustomOrder;
  for (const ExtensionEntry &entry : loadedCustom) {
    nextAll.append(entry);
    nextCustomOrder.append(entry.id);
  }

  m_settings = next;
  m_allExtensions = nextAll;
  m_customActionOrder = nextCustomOrder;
  rebuildEnabledList();
  m_activeConfigPath = filePath;

  if (migratedInlineCustom) {
    save();
  } else {
    Q_EMIT configReloaded();
  }
  return true;
}

void ConfigManager::syncCustomActionOrderFromExtensions()
{
  m_customActionOrder.clear();
  for (const ExtensionEntry &entry : m_allExtensions) {
    if (entry.category == QStringLiteral("custom")) {
      m_customActionOrder.append(entry.id);
    }
  }
}

void ConfigManager::rebuildEnabledList()
{
  m_enabledExtensions.clear();
  for (const ExtensionEntry &entry : m_allExtensions) {
    if (entry.enabled) {
      m_enabledExtensions.append(entry);
    }
  }
}

QVariantList ConfigManager::allActionsModel() const
{
  QVariantList list;
  list.reserve(m_allExtensions.size());
  for (const ExtensionEntry &entry : m_allExtensions) {
    QVariantMap m;
    m.insert(QStringLiteral("id"), entry.id);
    m.insert(QStringLiteral("name"), entry.name);
    m.insert(QStringLiteral("shortLabel"), entry.shortLabel);
    m.insert(QStringLiteral("category"), entry.category);
    m.insert(QStringLiteral("enabled"), entry.enabled);
    m.insert(QStringLiteral("iconOnly"), entry.iconOnly);
    m.insert(QStringLiteral("iconKey"), entry.iconKey);
    m.insert(QStringLiteral("iconName"), ActionRunner::resolveFreedesktopIconName(entry.iconKey));
    m.insert(QStringLiteral("matchRegex"), entry.matchRegex);
    m.insert(QStringLiteral("executionKind"), entry.executionKind);
    m.insert(QStringLiteral("payload"), entry.payload);
    m.insert(QStringLiteral("outputBehavior"), entry.outputBehavior);
    list.append(m);
  }
  return list;
}

QVariantList ConfigManager::scanInstalledApps()
{
  QStringList dirs = {
    QStringLiteral("/usr/share/applications"),
    QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation),
  };
  dirs.removeDuplicates();

  QVariantList results;
  QSet<QString> seenClasses;

  for (const QString &dirPath : dirs) {
    QDir dir(dirPath);
    if (!dir.exists()) {
      continue;
    }
    const QFileInfoList files = dir.entryInfoList(
      {QStringLiteral("*.desktop")},
      QDir::Files | QDir::Readable
    );
    for (const QFileInfo &fi : files) {
      QFile f(fi.absoluteFilePath());
      if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        continue;
      }
      QTextStream in(&f);
      bool inDesktopEntry = false;
      bool noDisplay = false;
      QString name;
      QString icon;
      QString wmClass;

      while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.startsWith(QLatin1Char('['))) {
          inDesktopEntry = (line == QStringLiteral("[Desktop Entry]"));
          continue;
        }
        if (!inDesktopEntry || line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
          continue;
        }
        if (line.startsWith(QStringLiteral("NoDisplay=true"))
            || line.startsWith(QStringLiteral("Hidden=true"))) {
          noDisplay = true;
          break;
        }
        if (name.isEmpty() && line.startsWith(QStringLiteral("Name="))) {
          name = line.mid(5).trimmed();
        } else if (icon.isEmpty() && line.startsWith(QStringLiteral("Icon="))) {
          icon = line.mid(5).trimmed();
        } else if (wmClass.isEmpty() && line.startsWith(QStringLiteral("StartupWMClass="))) {
          wmClass = line.mid(15).trimmed();
        }
      }

      if (noDisplay || name.isEmpty()) {
        continue;
      }

      const QString resourceClass = wmClass.isEmpty() ? fi.completeBaseName() : wmClass;
      const QString key = resourceClass.toLower();
      if (seenClasses.contains(key)) {
        continue;
      }
      seenClasses.insert(key);

      QVariantMap item;
      item.insert(QStringLiteral("name"), name);
      item.insert(QStringLiteral("icon"), icon.isEmpty() ? QStringLiteral("application-x-executable") : icon);
      item.insert(QStringLiteral("resourceClass"), resourceClass);
      results.append(item);
    }
  }

  std::sort(results.begin(), results.end(), [](const QVariant &a, const QVariant &b) {
    return a.toMap().value(QStringLiteral("name")).toString().compare(
      b.toMap().value(QStringLiteral("name")).toString(),
      Qt::CaseInsensitive
    ) < 0;
  });
  return results;
}

QVariantList ConfigManager::installedAppsModel() const
{
  if (!m_installedAppsScanned) {
    m_installedAppsCache = scanInstalledApps();
    m_installedAppsScanned = true;
  }
  return m_installedAppsCache;
}

bool ConfigManager::save()
{
  const QString targetPath = defaultUserConfigPath();

  QDir().mkpath(QFileInfo(targetPath).absolutePath());

  QJsonObject trigger;
  trigger.insert(QStringLiteral("autoPopupEnabled"), m_settings.autoPopupEnabled);
  trigger.insert(QStringLiteral("triggerMode"), m_settings.triggerMode);
  trigger.insert(QStringLiteral("shakeToTrigger"), m_settings.shakeToTrigger);
  trigger.insert(QStringLiteral("shakeSensitivity"), m_settings.shakeSensitivity);
  trigger.insert(QStringLiteral("debounceMs"), m_settings.debounceMs);
  trigger.insert(QStringLiteral("minChars"), m_settings.minChars);
  trigger.insert(QStringLiteral("maxChars"), m_settings.maxChars);
  trigger.insert(QStringLiteral("shortcutEnabled"), m_settings.shortcutEnabled);
  trigger.insert(QStringLiteral("shortcutFallback"), m_settings.shortcutFallback);
  trigger.insert(QStringLiteral("dismissTimeoutMs"), m_settings.dismissTimeoutMs);
  trigger.insert(QStringLiteral("klipperFallback"), m_settings.klipperFallback);

  QJsonObject customColors;
  customColors.insert(QStringLiteral("background"), m_settings.customBgColor);
  customColors.insert(QStringLiteral("border"), m_settings.customBorderColor);
  customColors.insert(QStringLiteral("text"), m_settings.customTextColor);
  customColors.insert(QStringLiteral("hoverAccent"), m_settings.customHoverColor);

  QJsonObject wayland;
  wayland.insert(QStringLiteral("layerLevel"), m_settings.layerLevel);
  wayland.insert(QStringLiteral("cursorOffsetY"), m_settings.cursorOffsetY);
  wayland.insert(QStringLiteral("popupTheme"), m_settings.popupTheme);
  wayland.insert(QStringLiteral("customColors"), customColors);
  wayland.insert(QStringLiteral("pasteBackend"), m_settings.pasteBackend);

  QJsonArray allowed;
  for (const QString &cls : m_settings.allowedWindowClasses) {
    allowed.append(cls);
  }

  QJsonArray excluded;
  for (const QString &cls : m_settings.excludedWindowClasses) {
    excluded.append(cls);
  }

  QJsonArray customOrderArr;
  syncCustomActionOrderFromExtensions();
  for (const QString &id : m_customActionOrder) {
    customOrderArr.append(id);
  }

  QJsonArray actions;
  for (const ExtensionEntry &entry : m_allExtensions) {
    if (entry.category == QStringLiteral("custom")) {
      continue;
    }
    actions.append(extensionToJson(entry));
  }

  QJsonObject root;
  root.insert(QStringLiteral("schemaVersion"), kCurrentSchemaVersion);
  root.insert(QStringLiteral("appName"), m_settings.appName);
  root.insert(QStringLiteral("searchEngineUrl"), m_settings.searchEngineUrl);
  root.insert(QStringLiteral("trigger"), trigger);
  root.insert(QStringLiteral("wayland"), wayland);
  root.insert(QStringLiteral("allowedWindowClasses"), allowed);
  root.insert(QStringLiteral("excludedWindowClasses"), excluded);
  root.insert(QStringLiteral("customActionOrder"), customOrderArr);
  root.insert(QStringLiteral("actions"), actions);

  m_saving = true;
  QSaveFile out(targetPath);
  bool ok = false;
  if (out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    out.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    ok = out.commit();
  }
  m_saving = false;

  if (ok) {
    m_activeConfigPath = targetPath;
    updateWatcher(targetPath);
    syncKWinBridgeConfig(false);
    Q_EMIT configReloaded();
  }
  return ok;
}

bool ConfigManager::setAutoPopupEnabled(bool enabled)
{
  if (m_settings.autoPopupEnabled == enabled) {
    return true;
  }
  m_settings.autoPopupEnabled = enabled;
  return save();
}

bool ConfigManager::saveGeneralSettings(
  bool autoPopup,
  int debounceMs,
  int minChars,
  int maxChars,
  int dismissTimeoutMs,
  bool klipperFallback,
  const QString &searchEngineUrl,
  const QString &triggerMode
)
{
  m_settings.autoPopupEnabled = autoPopup;
  if (isValidTriggerMode(triggerMode)) {
    m_settings.triggerMode = triggerMode;
  }
  m_settings.debounceMs = qBound(0, debounceMs, 5000);
  m_settings.minChars = qBound(1, minChars, 1000);
  m_settings.maxChars = qBound(m_settings.minChars, maxChars, 100000);
  m_settings.dismissTimeoutMs = (dismissTimeoutMs <= 0) ? 0 : qBound(500, dismissTimeoutMs, 60000);
  m_settings.klipperFallback = klipperFallback;
  const QString trimmedUrl = searchEngineUrl.trimmed();
  if (!trimmedUrl.isEmpty()) {
    m_settings.searchEngineUrl = trimmedUrl;
  }
  return save();
}

bool ConfigManager::saveShortcutSettings(bool enabled, const QString &sequence)
{
  m_settings.shortcutEnabled = enabled;
  const QString trimmed = sequence.trimmed();
  if (!trimmed.isEmpty()) {
    m_settings.shortcutFallback = trimmed;
  }
  return save();
}

bool ConfigManager::saveShakeSettings(bool shakeToTrigger, const QString &sensitivity)
{
  m_settings.shakeToTrigger = shakeToTrigger;
  const QString trimmed = sensitivity.trimmed();
  if (isValidShakeSensitivity(trimmed)) {
    m_settings.shakeSensitivity = trimmed;
  }
  return save();
}

bool ConfigManager::saveWaylandSettings(
  const QString &layerLevel,
  int cursorOffsetY,
  const QString &popupTheme,
  const QString &pasteBackend
)
{
  if (layerLevel == QStringLiteral("overlay") || layerLevel == QStringLiteral("top")) {
    m_settings.layerLevel = layerLevel;
  }
  m_settings.cursorOffsetY = qBound(0, cursorOffsetY, 200);
  if (popupTheme == QStringLiteral("system")
      || popupTheme == QStringLiteral("breeze-dark")
      || popupTheme == QStringLiteral("breeze-light")
      || popupTheme == QStringLiteral("custom")) {
    m_settings.popupTheme = popupTheme;
  }
  if (pasteBackend == QStringLiteral("libei")
      || pasteBackend == QStringLiteral("ydotool")
      || pasteBackend == QStringLiteral("wlcopy")) {
    m_settings.pasteBackend = pasteBackend;
  }
  return save();
}

bool ConfigManager::saveCustomColors(
  const QString &bg,
  const QString &border,
  const QString &text,
  const QString &hover
)
{
  if (!QColor::isValidColorName(bg.trimmed())
      || !QColor::isValidColorName(border.trimmed())
      || !QColor::isValidColorName(text.trimmed())
      || !QColor::isValidColorName(hover.trimmed())) {
    return false;
  }
  m_settings.customBgColor = QColor(bg.trimmed()).name(QColor::HexRgb).toUpper();
  m_settings.customBorderColor = QColor(border.trimmed()).name(QColor::HexRgb).toUpper();
  m_settings.customTextColor = QColor(text.trimmed()).name(QColor::HexRgb).toUpper();
  m_settings.customHoverColor = QColor(hover.trimmed()).name(QColor::HexRgb).toUpper();
  return save();
}

bool ConfigManager::resetCustomColors()
{
  const KPopSettings defaults;
  m_settings.customBgColor = defaults.customBgColor;
  m_settings.customBorderColor = defaults.customBorderColor;
  m_settings.customTextColor = defaults.customTextColor;
  m_settings.customHoverColor = defaults.customHoverColor;
  return save();
}

bool ConfigManager::addExcludedWindowClass(const QString &windowClass)
{
  const QString trimmed = windowClass.trimmed();
  if (trimmed.isEmpty() || m_settings.excludedWindowClasses.contains(trimmed, Qt::CaseInsensitive)) {
    return false;
  }
  m_settings.excludedWindowClasses.append(trimmed);
  return save();
}

bool ConfigManager::removeExcludedWindowClass(const QString &windowClass)
{
  const qsizetype before = m_settings.excludedWindowClasses.size();
  m_settings.excludedWindowClasses.removeAll(windowClass);
  if (m_settings.excludedWindowClasses.size() == before) {
    return false;
  }
  return save();
}

bool ConfigManager::addAllowedWindowClass(const QString &windowClass)
{
  const QString trimmed = windowClass.trimmed();
  if (trimmed.isEmpty() || m_settings.allowedWindowClasses.contains(trimmed, Qt::CaseInsensitive)) {
    return false;
  }
  m_settings.allowedWindowClasses.append(trimmed);
  return save();
}

bool ConfigManager::removeAllowedWindowClass(const QString &windowClass)
{
  const qsizetype before = m_settings.allowedWindowClasses.size();
  m_settings.allowedWindowClasses.removeAll(windowClass);
  if (m_settings.allowedWindowClasses.size() == before) {
    return false;
  }
  return save();
}

bool ConfigManager::setActionEnabled(const QString &actionId, bool enabled)
{
  for (ExtensionEntry &entry : m_allExtensions) {
    if (entry.id == actionId) {
      if (entry.enabled == enabled) {
        return true;
      }
      entry.enabled = enabled;
      rebuildEnabledList();
      if (entry.category == QStringLiteral("custom")) {
        if (!writeCustomActionFile(entry)) {
          return false;
        }
        updateWatcher(m_activeConfigPath);
        Q_EMIT configReloaded();
        return true;
      }
      return save();
    }
  }
  return false;
}

bool ConfigManager::setActionIconOnly(const QString &actionId, bool iconOnly)
{
  for (ExtensionEntry &entry : m_allExtensions) {
    if (entry.id == actionId) {
      if (entry.iconOnly == iconOnly) {
        return true;
      }
      entry.iconOnly = iconOnly;
      rebuildEnabledList();
      if (entry.category == QStringLiteral("custom")) {
        if (!writeCustomActionFile(entry)) {
          return false;
        }
        updateWatcher(m_activeConfigPath);
        Q_EMIT configReloaded();
        return true;
      }
      return save();
    }
  }
  return false;
}

bool ConfigManager::moveAction(const QString &actionId, int delta)
{
  if (delta == 0) {
    return false;
  }

  qsizetype idx = -1;
  for (qsizetype i = 0; i < m_allExtensions.size(); ++i) {
    if (m_allExtensions.at(i).id == actionId) {
      idx = i;
      break;
    }
  }
  if (idx < 0) {
    return false;
  }

  const QString category = m_allExtensions.at(idx).category;
  const qsizetype step = (delta < 0) ? -1 : 1;
  qsizetype targetIdx = idx + step;
  while (targetIdx >= 0 && targetIdx < m_allExtensions.size()) {
    if (m_allExtensions.at(targetIdx).category == category) {
      break;
    }
    targetIdx += step;
  }
  if (targetIdx < 0 || targetIdx >= m_allExtensions.size()) {
    return false;
  }

  m_allExtensions.swapItemsAt(idx, targetIdx);
  rebuildEnabledList();
  return save();
}

bool ConfigManager::addCustomAction(
  const QString &name,
  const QString &shortLabel,
  const QString &executionKind,
  const QString &payload,
  const QString &matchRegex,
  const QString &outputBehavior,
  bool iconOnly,
  const QString &iconKey
)
{
  const QString trimmedName = name.trimmed();
  const QString trimmedPayload = payload.trimmed();
  if (trimmedName.isEmpty() || trimmedPayload.isEmpty()) {
    return false;
  }

  QString slug = trimmedName.toLower();
  slug.replace(QRegularExpression(QStringLiteral("[^a-z0-9]+")), QStringLiteral("-"));
  slug.remove(QRegularExpression(QStringLiteral("^-+|-+$")));
  if (slug.isEmpty()) {
    slug = QStringLiteral("action");
  }

  QString baseId = QStringLiteral("custom-") + slug;
  QString id = baseId;
  int suffix = 2;
  auto exists = [this](const QString &candidate) {
    for (const ExtensionEntry &e : m_allExtensions) {
      if (e.id == candidate) return true;
    }
    return false;
  };
  while (exists(id)) {
    id = QStringLiteral("%1-%2").arg(baseId).arg(suffix++);
  }

  ExtensionEntry entry;
  entry.id = id;
  entry.name = trimmedName;
  entry.shortLabel = shortLabel.trimmed().isEmpty() ? trimmedName : shortLabel.trimmed();
  entry.category = QStringLiteral("custom");
  entry.enabled = true;
  entry.iconOnly = iconOnly;
  entry.iconKey = !iconKey.trimmed().isEmpty()
    ? iconKey.trimmed()
    : (executionKind == QStringLiteral("url")
        ? QStringLiteral("globe")
        : QStringLiteral("command"));
  entry.matchRegex = matchRegex.trimmed();
  entry.executionKind = (executionKind == QStringLiteral("url") || executionKind == QStringLiteral("krunner"))
    ? executionKind
    : QStringLiteral("shell");
  entry.payload = trimmedPayload;
  entry.outputBehavior = (outputBehavior == QStringLiteral("replace")
                          || outputBehavior == QStringLiteral("notify")
                          || outputBehavior == QStringLiteral("open"))
    ? outputBehavior
    : QStringLiteral("copy");

  entry.sourceFilePath = defaultUserActionsDir() + QLatin1Char('/') + entry.id + QStringLiteral(".json");
  if (!writeCustomActionFile(entry)) {
    return false;
  }

  m_allExtensions.append(entry);
  rebuildEnabledList();
  return save();
}

bool ConfigManager::updateCustomAction(
  const QString &actionId,
  const QString &name,
  const QString &shortLabel,
  const QString &executionKind,
  const QString &payload,
  const QString &matchRegex,
  const QString &outputBehavior,
  bool iconOnly,
  const QString &iconKey
)
{
  const QString trimmedName = name.trimmed();
  const QString trimmedPayload = payload.trimmed();
  if (actionId.isEmpty() || trimmedName.isEmpty() || trimmedPayload.isEmpty()) {
    return false;
  }

  for (ExtensionEntry &entry : m_allExtensions) {
    if (entry.id == actionId && entry.category == QStringLiteral("custom")) {
      entry.name = trimmedName;
      entry.shortLabel = shortLabel.trimmed().isEmpty() ? trimmedName : shortLabel.trimmed();
      entry.iconOnly = iconOnly;
      entry.matchRegex = matchRegex.trimmed();
      entry.executionKind = (executionKind == QStringLiteral("url") || executionKind == QStringLiteral("krunner"))
        ? executionKind
        : QStringLiteral("shell");
      entry.iconKey = !iconKey.trimmed().isEmpty()
        ? iconKey.trimmed()
        : (entry.executionKind == QStringLiteral("url")
            ? QStringLiteral("globe")
            : QStringLiteral("command"));
      entry.payload = trimmedPayload;
      entry.outputBehavior = (outputBehavior == QStringLiteral("replace")
                              || outputBehavior == QStringLiteral("notify")
                              || outputBehavior == QStringLiteral("open"))
        ? outputBehavior
        : QStringLiteral("copy");
      if (!writeCustomActionFile(entry)) {
        return false;
      }
      rebuildEnabledList();
      updateWatcher(m_activeConfigPath);
      Q_EMIT configReloaded();
      return true;
    }
  }
  return false;
}

bool ConfigManager::removeCustomAction(const QString &actionId)
{
  for (qsizetype i = 0; i < m_allExtensions.size(); ++i) {
    if (m_allExtensions.at(i).id == actionId
        && m_allExtensions.at(i).category == QStringLiteral("custom")) {
      QString filePath = m_allExtensions.at(i).sourceFilePath;
      if (filePath.isEmpty()) {
        filePath = defaultUserActionsDir() + QLatin1Char('/') + actionId + QStringLiteral(".json");
      }
      const bool prevSaving = m_saving;
      m_saving = true;
      if (QFile::exists(filePath)) {
        QFile::remove(filePath);
      }
      m_saving = prevSaving;

      m_allExtensions.removeAt(i);
      rebuildEnabledList();
      return save();
    }
  }
  return false;
}

bool ConfigManager::openCustomActionsFolder()
{
  seedUserActionsDirIfMissing(m_activeConfigPath);
  const QString dir = defaultUserActionsDir();
  QDir().mkpath(dir);
  updateWatcher(m_activeConfigPath);
  return QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}

QString ConfigManager::autostartFilePath() const
{
  return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)
    + QStringLiteral("/autostart/org.kde.kpop.desktop");
}

void ConfigManager::refreshAutostartState()
{
  bool next = false;
  QFile file(autostartFilePath());
  if (file.exists() && file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    next = true;
    QTextStream in(&file);
    while (!in.atEnd()) {
      const QString line = in.readLine().trimmed();
      if (line.compare(QStringLiteral("Hidden=true"), Qt::CaseInsensitive) == 0
          || line.compare(QStringLiteral("X-GNOME-Autostart-enabled=false"), Qt::CaseInsensitive) == 0) {
        next = false;
        break;
      }
    }
  }
  if (m_autostartEnabled != next) {
    m_autostartEnabled = next;
    Q_EMIT autostartChanged();
  }
}

bool ConfigManager::setAutostartEnabled(bool enabled)
{
  const QString path = autostartFilePath();
  if (enabled) {
    const QFileInfo fi(path);
    if (!QDir().mkpath(fi.absolutePath())) {
      return false;
    }
    QString execPath = QCoreApplication::applicationFilePath();
    if (execPath.isEmpty()) {
      execPath = QStringLiteral("kpop");
    }
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
      return false;
    }
    const QString content = QStringLiteral(
      "[Desktop Entry]\n"
      "Type=Application\n"
      "Name=KPop\n"
      "GenericName=Wayland Selection Bar\n"
      "Comment=Floating selection toolbar for KDE Plasma 6 Wayland\n"
      "Exec=%1\n"
      "Icon=org.kde.kpop\n"
      "Terminal=false\n"
      "Categories=Utility;KDE;\n"
      "StartupNotify=false\n"
      "X-GNOME-Autostart-enabled=true\n"
    ).arg(execPath);
    out.write(content.toUtf8());
    if (!out.commit()) {
      return false;
    }
  } else {
    if (QFile::exists(path) && !QFile::remove(path)) {
      return false;
    }
  }

  if (m_autostartEnabled != enabled) {
    m_autostartEnabled = enabled;
    Q_EMIT autostartChanged();
  }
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

  const QString actionsDirPath = defaultUserActionsDir();
  QDir actionsDir(actionsDirPath);
  if (actionsDir.exists()) {
    m_watcher.addPath(actionsDirPath);
    const QFileInfoList actionFiles = actionsDir.entryInfoList(
      {QStringLiteral("*.json")},
      QDir::Files | QDir::Readable
    );
    for (const QFileInfo &fi : actionFiles) {
      m_watcher.addPath(fi.absoluteFilePath());
    }
  }
}

QString ConfigManager::pasteBackendStatus(const QString &backend) const
{
  if (backend == QStringLiteral("wlcopy")) {
    return QStringLiteral("Ready (copies to clipboard; press Ctrl+V)");
  }
  if (backend == QStringLiteral("ydotool")) {
    return QStandardPaths::findExecutable(QStringLiteral("ydotool")).isEmpty()
      ? QStringLiteral("ydotool not found in PATH")
      : QStringLiteral("ydotool found in PATH");
  }
  const QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.isConnected() || !bus.interface()) {
    return QStringLiteral("Session D-Bus unavailable");
  }
  return bus.interface()->isServiceRegistered(QStringLiteral("org.freedesktop.portal.Desktop"))
    ? QStringLiteral("Ready (RemoteDesktop portal available)")
    : QStringLiteral("xdg-desktop-portal not running");
}
