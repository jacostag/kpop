#include "SelectionMonitor.h"

#include "ConfigManager.h"

#include <KSystemClipboard>
#include <QDateTime>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QMimeData>

namespace {
QString defaultKlipperReader()
{
  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.isConnected()) {
    return QString();
  }

  QDBusInterface klipper(
    QStringLiteral("org.kde.klipper"),
    QStringLiteral("/klipper"),
    QStringLiteral("org.kde.klipper.klipper"),
    bus
  );
  if (!klipper.isValid()) {
    return QString();
  }
  klipper.setTimeout(300);

  const QDBusReply<QString> reply = klipper.call(QStringLiteral("getClipboardContents"));
  return reply.isValid() ? reply.value() : QString();
}
}

SelectionMonitor::SelectionMonitor(ConfigManager *configManager, QObject *parent)
  : QObject(parent)
  , m_config(configManager)
  , m_klipperReader(defaultKlipperReader)
{
  m_debounceTimer.setSingleShot(true);
  connect(&m_debounceTimer, &QTimer::timeout, this, &SelectionMonitor::evaluateSelection);

  m_autoDismissTimer.setSingleShot(true);
  connect(&m_autoDismissTimer, &QTimer::timeout, this, &SelectionMonitor::dismiss);

  if (m_config) {
    connect(m_config, &ConfigManager::configReloaded, this, &SelectionMonitor::applyConfig);
  }
  applyConfig();
  seedObservedClipboard();

  // KSystemClipboard uses Wayland ext-data-control-v1 on KDE Plasma 6
  if (auto *clipboard = KSystemClipboard::instance()) {
    connect(
      clipboard,
      &KSystemClipboard::changed,
      this,
      &SelectionMonitor::onClipboardChanged
    );
  }
}

void SelectionMonitor::applyConfig()
{
  if (!m_config) {
    return;
  }
  const KPopSettings &s = m_config->settings();
  m_autoPopupEnabled = s.autoPopupEnabled;
  m_triggerMode = s.triggerMode;
  m_shakeToTrigger = s.shakeToTrigger;
  m_shakeSensitivity = s.shakeSensitivity;
  m_klipperFallbackEnabled = s.klipperFallback;
  m_minChars = s.minChars;
  m_maxChars = s.maxChars;
  m_dismissTimeoutMs = s.dismissTimeoutMs;
  m_allowedClasses = s.allowedWindowClasses;
  m_excludedClasses = s.excludedWindowClasses;
  m_debounceTimer.setInterval(s.debounceMs);
  if (m_dismissTimeoutMs > 0) {
    m_autoDismissTimer.setInterval(m_dismissTimeoutMs);
  } else {
    m_autoDismissTimer.stop();
  }
  if (!m_autoPopupEnabled
      || m_triggerMode == QStringLiteral("manual")
      || m_triggerMode == QStringLiteral("shake")) {
    m_debounceTimer.stop();
    if (!m_autoPopupEnabled) {
      dismiss();
    }
  }
}

QString SelectionMonitor::makeClipboardKey(const QString &text)
{
  return text.trimmed();
}

void SelectionMonitor::setKlipperReader(std::function<QString()> reader)
{
  m_klipperReader = std::move(reader);
}

QString SelectionMonitor::readSystemClipboardText(QClipboard::Mode mode) const
{
  auto *clipboard = KSystemClipboard::instance();
  if (!clipboard) {
    return QString();
  }
  const QMimeData *mime = clipboard->mimeData(mode);
  return (mime && mime->hasText()) ? mime->text() : QString();
}

QString SelectionMonitor::readKlipperClipboard() const
{
  if (!m_klipperFallbackEnabled || !m_klipperReader) {
    return QString();
  }
  return m_klipperReader();
}

void SelectionMonitor::seedObservedClipboard()
{
  QString initial = readSystemClipboardText(QClipboard::Selection);
  if (initial.trimmed().isEmpty()) {
    initial = readSystemClipboardText(QClipboard::Clipboard);
  }
  if (initial.trimmed().isEmpty()) {
    initial = readKlipperClipboard();
  }
  if (!initial.trimmed().isEmpty()) {
    m_lastObservedClipboardKey = makeClipboardKey(initial);
  }
}

void SelectionMonitor::recordObservedClipboard(const QString &text)
{
  const QString key = makeClipboardKey(text);
  if (!key.isEmpty()) {
    m_lastObservedClipboardKey = key;
  }
}

void SelectionMonitor::setHovered(bool hovered)
{
  if (m_hovered == hovered) {
    return;
  }
  m_hovered = hovered;
  if (m_hovered) {
    m_autoDismissTimer.stop();
  } else if (m_visible && m_dismissTimeoutMs > 0) {
    m_autoDismissTimer.start(m_dismissTimeoutMs);
  }
}

QString SelectionMonitor::resolveSelectionCandidate(
  const QString &primaryText,
  const QString &clipboardText,
  bool allowDuplicate
) const
{
  const QString primaryKey = makeClipboardKey(primaryText);

  if (allowDuplicate) {
    if (!primaryKey.isEmpty()) {
      return primaryText;
    }
    if (!clipboardText.trimmed().isEmpty()) {
      return clipboardText;
    }
    const QString klipperText = readKlipperClipboard();
    if (!klipperText.trimmed().isEmpty()) {
      return klipperText;
    }
    return QString();
  }

  if (!primaryKey.isEmpty() && primaryKey != m_lastObservedClipboardKey) {
    return primaryText;
  }

  // Unfocused Wayland clients can return empty or stale clipboard text;
  // fall back to Klipper D-Bus when enabled.
  const QString klipperText = readKlipperClipboard();
  const QString klipperKey = makeClipboardKey(klipperText);
  if (!klipperKey.isEmpty() && klipperKey != m_lastObservedClipboardKey) {
    return klipperText;
  }

  return QString();
}

void SelectionMonitor::updatePointerContext(int x, int y, const QString &resourceClass)
{
  m_lastCursorPos = QPoint(x, y);
  const QString trimmed = resourceClass.trimmed();
  m_activeWindowClass = trimmed;

  if (!trimmed.isEmpty()
      && trimmed.compare(QStringLiteral("kpop"), Qt::CaseInsensitive) != 0
      && trimmed.compare(QStringLiteral("org.kde.kpop"), Qt::CaseInsensitive) != 0
      && !m_recentWindowClasses.contains(trimmed, Qt::CaseInsensitive)) {
    m_recentWindowClasses.prepend(trimmed);
    while (m_recentWindowClasses.size() > 25) {
      m_recentWindowClasses.removeLast();
    }
    Q_EMIT recentWindowClassesChanged();
  }

  feedPointerSample(x, y, QDateTime::currentMSecsSinceEpoch());
}

bool SelectionMonitor::isShakeEnabled() const
{
  return m_autoPopupEnabled
    && (m_triggerMode == QStringLiteral("shake") || m_shakeToTrigger);
}

bool SelectionMonitor::feedPointerSample(int x, int y, qint64 nowMs)
{
  int minSwingPx = 28;
  int requiredReversals = 4;
  qint64 windowMs = 450;
  qint64 cooldownMs = 800;

  if (m_shakeSensitivity == QStringLiteral("high")) {
    minSwingPx = 18;
    requiredReversals = 3;
    windowMs = 500;
    cooldownMs = 700;
  } else if (m_shakeSensitivity == QStringLiteral("low")) {
    minSwingPx = 42;
    requiredReversals = 5;
    windowMs = 420;
    cooldownMs = 900;
  }

  if (!m_hasLastSample || (nowMs - m_lastSampleMs) > windowMs) {
    m_hasLastSample = true;
    m_lastSampleX = x;
    m_lastSampleY = y;
    m_lastSampleMs = nowMs;
    m_lastDirX = 0;
    m_lastDirY = 0;
    m_accumX = 0;
    m_accumY = 0;
    m_reversalTimestamps.clear();
    return false;
  }

  const int dx = x - m_lastSampleX;
  const int dy = y - m_lastSampleY;
  m_lastSampleX = x;
  m_lastSampleY = y;
  m_lastSampleMs = nowMs;

  auto updateAxis = [&](int delta, int &lastDir, int &accum) {
    if (delta == 0) {
      return;
    }
    const int sign = (delta > 0) ? 1 : -1;
    if (lastDir == 0) {
      accum += delta;
      if (qAbs(accum) >= minSwingPx) {
        lastDir = (accum > 0) ? 1 : -1;
        accum = 0;
      }
    } else if (sign == lastDir) {
      accum = 0;
    } else {
      accum += delta;
      if (qAbs(accum) >= minSwingPx) {
        lastDir = -lastDir;
        accum = 0;
        m_reversalTimestamps.append(nowMs);
      }
    }
  };

  updateAxis(dx, m_lastDirX, m_accumX);
  updateAxis(dy, m_lastDirY, m_accumY);

  while (!m_reversalTimestamps.isEmpty() && (nowMs - m_reversalTimestamps.first()) > windowMs) {
    m_reversalTimestamps.removeFirst();
  }

  if (m_reversalTimestamps.size() >= requiredReversals
      && (m_lastShakeTriggerMs == 0 || (nowMs - m_lastShakeTriggerMs) >= cooldownMs)) {
    m_reversalTimestamps.clear();
    m_lastDirX = 0;
    m_lastDirY = 0;
    m_accumX = 0;
    m_accumY = 0;

    if (isShakeEnabled() && isWindowAllowed()) {
      m_lastShakeTriggerMs = nowMs;
      triggerManually();
      return true;
    }
  }
  return false;
}

bool SelectionMonitor::acceptsTriggerMode(QClipboard::Mode mode) const
{
  if (!m_autoPopupEnabled
      || m_triggerMode == QStringLiteral("manual")
      || m_triggerMode == QStringLiteral("shake")) {
    return false;
  }
  if (m_triggerMode == QStringLiteral("copy")) {
    return mode == QClipboard::Clipboard;
  }
  if (m_triggerMode == QStringLiteral("both")) {
    return mode == QClipboard::Selection || mode == QClipboard::Clipboard;
  }
  return mode == QClipboard::Selection;
}

void SelectionMonitor::onClipboardChanged(QClipboard::Mode mode)
{
  if (!acceptsTriggerMode(mode)) {
    return;
  }
  m_pendingMode = mode;
  m_debounceTimer.start();
}

bool SelectionMonitor::acceptsSelectionText(const QString &text) const
{
  const QString trimmed = text.trimmed();
  return trimmed.length() >= m_minChars && trimmed.length() <= m_maxChars;
}

void SelectionMonitor::evaluateSelection()
{
  if (!isWindowAllowed()) {
    dismiss();
    return;
  }

  const QString triggeredText = readSystemClipboardText(m_pendingMode);
  const QString text = resolveSelectionCandidate(triggeredText, QString(), false);
  if (!acceptsSelectionText(text)) {
    return;
  }

  m_lastObservedClipboardKey = makeClipboardKey(text);
  m_currentText = text;
  m_visible = true;
  Q_EMIT currentTextChanged();
  Q_EMIT visibleChanged();
  Q_EMIT popupRequested(m_currentText, m_lastCursorPos.x(), m_lastCursorPos.y());
  if (m_dismissTimeoutMs > 0 && !m_hovered) {
    m_autoDismissTimer.start(m_dismissTimeoutMs);
  } else {
    m_autoDismissTimer.stop();
  }
}

void SelectionMonitor::triggerManually()
{
  const QString primaryText = readSystemClipboardText(QClipboard::Selection);
  const QString clipboardText = readSystemClipboardText(QClipboard::Clipboard);
  const QString text = resolveSelectionCandidate(primaryText, clipboardText, true);

  if (text.trimmed().isEmpty()) {
    return;
  }

  m_lastObservedClipboardKey = makeClipboardKey(text);
  m_currentText = text;
  m_visible = true;
  Q_EMIT currentTextChanged();
  Q_EMIT visibleChanged();
  Q_EMIT popupRequested(m_currentText, m_lastCursorPos.x(), m_lastCursorPos.y());
  if (m_dismissTimeoutMs > 0 && !m_hovered) {
    m_autoDismissTimer.start(m_dismissTimeoutMs);
  } else {
    m_autoDismissTimer.stop();
  }
}

void SelectionMonitor::dismiss()
{
  if (!m_visible) {
    return;
  }
  m_autoDismissTimer.stop();
  m_hovered = false;
  m_visible = false;
  Q_EMIT visibleChanged();
}

void SelectionMonitor::openSettings()
{
  Q_EMIT openSettingsRequested();
}

bool SelectionMonitor::isExcludedWindow() const
{
  return m_excludedClasses.contains(m_activeWindowClass, Qt::CaseInsensitive);
}

bool SelectionMonitor::isWindowAllowed() const
{
  if (!m_allowedClasses.isEmpty()
      && !m_allowedClasses.contains(m_activeWindowClass, Qt::CaseInsensitive)) {
    return false;
  }
  return !isExcludedWindow();
}
