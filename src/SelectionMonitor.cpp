#include "SelectionMonitor.h"

#include "ConfigManager.h"

#include <KSystemClipboard>
#include <QMimeData>

SelectionMonitor::SelectionMonitor(ConfigManager *configManager, QObject *parent)
  : QObject(parent)
  , m_config(configManager)
{
  m_debounceTimer.setSingleShot(true);
  connect(&m_debounceTimer, &QTimer::timeout, this, &SelectionMonitor::evaluateSelection);

  m_autoDismissTimer.setSingleShot(true);
  connect(&m_autoDismissTimer, &QTimer::timeout, this, &SelectionMonitor::dismiss);

  if (m_config) {
    connect(m_config, &ConfigManager::configReloaded, this, &SelectionMonitor::applyConfig);
  }
  applyConfig();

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
  m_minChars = s.minChars;
  m_maxChars = s.maxChars;
  m_excludedClasses = s.excludedWindowClasses;
  m_debounceTimer.setInterval(s.debounceMs);
  m_autoDismissTimer.setInterval(s.dismissTimeoutMs);
}

void SelectionMonitor::updatePointerContext(int x, int y, const QString &resourceClass)
{
  m_lastCursorPos = QPoint(x, y);
  m_activeWindowClass = resourceClass;
}

void SelectionMonitor::onClipboardChanged(QClipboard::Mode mode)
{
  if (!m_autoPopupEnabled || mode != QClipboard::Selection) {
    return;
  }
  m_debounceTimer.start();
}

bool SelectionMonitor::acceptsSelectionText(const QString &text) const
{
  const QString trimmed = text.trimmed();
  return trimmed.length() >= m_minChars && trimmed.length() <= m_maxChars;
}

void SelectionMonitor::evaluateSelection()
{
  if (isExcludedWindow()) {
    dismiss();
    return;
  }

  auto *clipboard = KSystemClipboard::instance();
  if (!clipboard) {
    return;
  }

  const QMimeData *mime = clipboard->mimeData(QClipboard::Selection);
  if (!mime || !mime->hasText()) {
    return;
  }

  const QString text = mime->text();
  if (!acceptsSelectionText(text)) {
    return;
  }

  m_currentText = text;
  m_visible = true;
  Q_EMIT currentTextChanged();
  Q_EMIT visibleChanged();
  Q_EMIT popupRequested(m_currentText, m_lastCursorPos.x(), m_lastCursorPos.y());
  m_autoDismissTimer.start();
}

void SelectionMonitor::triggerManually()
{
  auto *clipboard = KSystemClipboard::instance();
  if (!clipboard) {
    return;
  }

  const QMimeData *mime = clipboard->mimeData(QClipboard::Selection);
  QString text = (mime && mime->hasText()) ? mime->text() : QString();

  // Fallback to regular clipboard if primary selection is empty
  if (text.trimmed().isEmpty()) {
    const QMimeData *clip = clipboard->mimeData(QClipboard::Clipboard);
    if (clip && clip->hasText()) {
      text = clip->text();
    }
  }

  if (text.trimmed().isEmpty()) {
    return;
  }

  m_currentText = text;
  m_visible = true;
  Q_EMIT currentTextChanged();
  Q_EMIT visibleChanged();
  Q_EMIT popupRequested(m_currentText, m_lastCursorPos.x(), m_lastCursorPos.y());
  m_autoDismissTimer.start();
}

void SelectionMonitor::dismiss()
{
  if (!m_visible) {
    return;
  }
  m_autoDismissTimer.stop();
  m_visible = false;
  Q_EMIT visibleChanged();
}

bool SelectionMonitor::isExcludedWindow() const
{
  return m_excludedClasses.contains(m_activeWindowClass, Qt::CaseInsensitive);
}
