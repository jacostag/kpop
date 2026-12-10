#include "EiKeyInjector.h"

#include <libei.h>
#include <linux/input-event-codes.h>
#include <unistd.h>

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <QDBusUnixFileDescriptor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTimer>

namespace {
constexpr const char *kPortalService = "org.freedesktop.portal.Desktop";
constexpr const char *kPortalPath = "/org/freedesktop/portal/desktop";
constexpr const char *kRemoteDesktopIface = "org.freedesktop.portal.RemoteDesktop";
constexpr const char *kRequestIface = "org.freedesktop.portal.Request";
constexpr uint kDeviceTypeKeyboard = 1u;
constexpr uint kPersistModePersistent = 2u;
}

EiKeyInjector::EiKeyInjector(QObject *parent)
  : QObject(parent)
{
}

EiKeyInjector::~EiKeyInjector()
{
  teardownEi();
}

bool EiKeyInjector::isReady() const
{
  return m_ei != nullptr && m_keyboard != nullptr && m_deviceReady;
}

void EiKeyInjector::sendPaste()
{
  m_pending.enqueue(ShortcutKind::Paste);
  if (isReady()) {
    flushPending();
  } else {
    ensureConnected();
  }
}

void EiKeyInjector::sendCut()
{
  m_pending.enqueue(ShortcutKind::Cut);
  if (isReady()) {
    flushPending();
  } else {
    ensureConnected();
  }
}

void EiKeyInjector::ensureConnected()
{
  if (m_connecting || isReady()) {
    return;
  }
  m_connecting = true;
  beginPortalSession();
}

QString EiKeyInjector::tokenFilePath() const
{
  return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)
    + QStringLiteral("/kpop/portal-token");
}

QString EiKeyInjector::loadRestoreToken() const
{
  QFile file(tokenFilePath());
  if (!file.open(QIODevice::ReadOnly)) {
    return QString();
  }
  return QString::fromUtf8(file.readAll()).trimmed();
}

void EiKeyInjector::saveRestoreToken(const QString &token) const
{
  if (token.isEmpty()) {
    return;
  }
  const QString path = tokenFilePath();
  QDir().mkpath(QFileInfo(path).absolutePath());
  QFile file(path);
  if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    file.write(token.toUtf8());
  }
}

QString EiKeyInjector::nextHandleToken(const QString &prefix)
{
  ++m_tokenCounter;
  return QStringLiteral("kpop_%1_%2_%3")
    .arg(prefix)
    .arg(QCoreApplication::applicationPid())
    .arg(m_tokenCounter);
}

QString EiKeyInjector::expectedRequestPath(const QString &token) const
{
  QString sender = QDBusConnection::sessionBus().baseService();
  if (sender.startsWith(QLatin1Char(':'))) {
    sender.remove(0, 1);
  }
  sender.replace(QLatin1Char('.'), QLatin1Char('_'));
  return QStringLiteral("/org/freedesktop/portal/desktop/request/%1/%2").arg(sender, token);
}

void EiKeyInjector::beginPortalSession()
{
  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.isConnected()) {
    failAndFallback(QStringLiteral("Session D-Bus is unavailable"));
    return;
  }

  const QString handleToken = nextHandleToken(QStringLiteral("create"));
  const QString sessionToken = nextHandleToken(QStringLiteral("session"));
  const QString reqPath = expectedRequestPath(handleToken);

  bus.connect(
    QString::fromLatin1(kPortalService),
    reqPath,
    QString::fromLatin1(kRequestIface),
    QStringLiteral("Response"),
    this,
    SLOT(onPortalCreateSessionResponse(uint,QVariantMap))
  );

  QDBusInterface portal(
    QString::fromLatin1(kPortalService),
    QString::fromLatin1(kPortalPath),
    QString::fromLatin1(kRemoteDesktopIface),
    bus
  );

  QVariantMap options;
  options.insert(QStringLiteral("handle_token"), handleToken);
  options.insert(QStringLiteral("session_handle_token"), sessionToken);

  const QDBusReply<QDBusObjectPath> reply = portal.call(QStringLiteral("CreateSession"), options);
  if (!reply.isValid()) {
    failAndFallback(QStringLiteral("RemoteDesktop CreateSession failed: %1").arg(reply.error().message()));
  }
}

void EiKeyInjector::onPortalCreateSessionResponse(uint response, const QVariantMap &results)
{
  if (response != 0) {
    failAndFallback(QStringLiteral("RemoteDesktop CreateSession declined"));
    return;
  }

  m_sessionHandle = results.value(QStringLiteral("session_handle")).toString();
  if (m_sessionHandle.isEmpty()) {
    failAndFallback(QStringLiteral("RemoteDesktop returned empty session_handle"));
    return;
  }

  callSelectDevices();
}

void EiKeyInjector::callSelectDevices()
{
  QDBusConnection bus = QDBusConnection::sessionBus();
  const QString handleToken = nextHandleToken(QStringLiteral("select"));
  const QString reqPath = expectedRequestPath(handleToken);

  bus.connect(
    QString::fromLatin1(kPortalService),
    reqPath,
    QString::fromLatin1(kRequestIface),
    QStringLiteral("Response"),
    this,
    SLOT(onPortalSelectDevicesResponse(uint,QVariantMap))
  );

  QDBusInterface portal(
    QString::fromLatin1(kPortalService),
    QString::fromLatin1(kPortalPath),
    QString::fromLatin1(kRemoteDesktopIface),
    bus
  );

  QVariantMap options;
  options.insert(QStringLiteral("handle_token"), handleToken);
  options.insert(QStringLiteral("types"), kDeviceTypeKeyboard);
  options.insert(QStringLiteral("persist_mode"), kPersistModePersistent);

  const QString token = loadRestoreToken();
  if (!token.isEmpty()) {
    options.insert(QStringLiteral("restore_token"), token);
  }

  const QDBusReply<QDBusObjectPath> reply = portal.call(
    QStringLiteral("SelectDevices"),
    QVariant::fromValue(QDBusObjectPath(m_sessionHandle)),
    options
  );
  if (!reply.isValid()) {
    failAndFallback(QStringLiteral("RemoteDesktop SelectDevices failed: %1").arg(reply.error().message()));
  }
}

void EiKeyInjector::onPortalSelectDevicesResponse(uint response, const QVariantMap &)
{
  if (response != 0) {
    failAndFallback(QStringLiteral("RemoteDesktop SelectDevices declined"));
    return;
  }
  callStartSession();
}

void EiKeyInjector::callStartSession()
{
  QDBusConnection bus = QDBusConnection::sessionBus();
  const QString handleToken = nextHandleToken(QStringLiteral("start"));
  const QString reqPath = expectedRequestPath(handleToken);

  bus.connect(
    QString::fromLatin1(kPortalService),
    reqPath,
    QString::fromLatin1(kRequestIface),
    QStringLiteral("Response"),
    this,
    SLOT(onPortalStartResponse(uint,QVariantMap))
  );

  QDBusInterface portal(
    QString::fromLatin1(kPortalService),
    QString::fromLatin1(kPortalPath),
    QString::fromLatin1(kRemoteDesktopIface),
    bus
  );

  QVariantMap options;
  options.insert(QStringLiteral("handle_token"), handleToken);

  const QDBusReply<QDBusObjectPath> reply = portal.call(
    QStringLiteral("Start"),
    QVariant::fromValue(QDBusObjectPath(m_sessionHandle)),
    QString(),
    options
  );
  if (!reply.isValid()) {
    failAndFallback(QStringLiteral("RemoteDesktop Start failed: %1").arg(reply.error().message()));
  }
}

void EiKeyInjector::onPortalStartResponse(uint response, const QVariantMap &results)
{
  if (response != 0) {
    failAndFallback(QStringLiteral("RemoteDesktop Start was cancelled by user"));
    return;
  }

  const QString restoreToken = results.value(QStringLiteral("restore_token")).toString();
  if (!restoreToken.isEmpty()) {
    saveRestoreToken(restoreToken);
  }

  callConnectToEis();
}

void EiKeyInjector::callConnectToEis()
{
  QDBusInterface portal(
    QString::fromLatin1(kPortalService),
    QString::fromLatin1(kPortalPath),
    QString::fromLatin1(kRemoteDesktopIface),
    QDBusConnection::sessionBus()
  );

  const QDBusReply<QDBusUnixFileDescriptor> reply = portal.call(
    QStringLiteral("ConnectToEIS"),
    QVariant::fromValue(QDBusObjectPath(m_sessionHandle)),
    QVariantMap{}
  );

  if (!reply.isValid() || !reply.value().isValid()) {
    failAndFallback(QStringLiteral("RemoteDesktop ConnectToEIS failed: %1").arg(reply.error().message()));
    return;
  }

  const int dupFd = ::dup(reply.value().fileDescriptor());
  if (dupFd < 0) {
    failAndFallback(QStringLiteral("Failed to duplicate EIS file descriptor"));
    return;
  }

  setupEiFromFd(dupFd);
}

void EiKeyInjector::setupEiFromFd(int fd)
{
  teardownEi();

  m_ei = ei_new_sender(this);
  if (!m_ei) {
    ::close(fd);
    failAndFallback(QStringLiteral("ei_new_sender() returned null"));
    return;
  }

  ei_configure_name(m_ei, "kpop");

  if (ei_setup_backend_fd(m_ei, fd) != 0) {
    ei_unref(m_ei);
    m_ei = nullptr;
    failAndFallback(QStringLiteral("ei_setup_backend_fd() failed"));
    return;
  }

  const int eiFd = ei_get_fd(m_ei);
  m_notifier = new QSocketNotifier(eiFd, QSocketNotifier::Read, this);
  connect(m_notifier, &QSocketNotifier::activated, this, &EiKeyInjector::onEiReadable);

  // Process any initial buffered messages immediately.
  onEiReadable();
}

void EiKeyInjector::onEiReadable()
{
  if (!m_ei) {
    return;
  }

  ei_dispatch(m_ei);

  while (struct ei_event *event = ei_get_event(m_ei)) {
    switch (ei_event_get_type(event)) {
    case EI_EVENT_CONNECT:
      break;
    case EI_EVENT_DISCONNECT:
      ei_event_unref(event);
      teardownEi();
      Q_EMIT readyChanged(false);
      return;
    case EI_EVENT_SEAT_ADDED: {
      struct ei_seat *seat = ei_event_get_seat(event);
      if (!m_seat && ei_seat_has_capability(seat, EI_DEVICE_CAP_KEYBOARD)) {
        m_seat = ei_seat_ref(seat);
        ei_seat_bind_capabilities(m_seat, EI_DEVICE_CAP_KEYBOARD, nullptr);
      }
      break;
    }
    case EI_EVENT_DEVICE_ADDED: {
      struct ei_device *dev = ei_event_get_device(event);
      if (!m_keyboard && ei_device_has_capability(dev, EI_DEVICE_CAP_KEYBOARD)) {
        m_keyboard = ei_device_ref(dev);
      }
      break;
    }
    case EI_EVENT_DEVICE_REMOVED: {
      struct ei_device *dev = ei_event_get_device(event);
      if (dev == m_keyboard) {
        ei_device_unref(m_keyboard);
        m_keyboard = nullptr;
        m_deviceReady = false;
        m_emulating = false;
        Q_EMIT readyChanged(false);
      }
      break;
    }
    case EI_EVENT_DEVICE_RESUMED: {
      struct ei_device *dev = ei_event_get_device(event);
      if (dev == m_keyboard) {
        m_connecting = false;
        m_deviceReady = true;
        if (!m_emulating) {
          ei_device_start_emulating(m_keyboard, ++m_sequence);
          m_emulating = true;
        }
        Q_EMIT readyChanged(true);
        flushPending();
      }
      break;
    }
    case EI_EVENT_DEVICE_PAUSED: {
      struct ei_device *dev = ei_event_get_device(event);
      if (dev == m_keyboard) {
        m_deviceReady = false;
        m_emulating = false;
        Q_EMIT readyChanged(false);
      }
      break;
    }
    default:
      break;
    }
    ei_event_unref(event);
  }
}

void EiKeyInjector::flushPending()
{
  if (!isReady()) {
    return;
  }

  while (!m_pending.isEmpty()) {
    const ShortcutKind kind = m_pending.dequeue();
    const uint32_t key = (kind == ShortcutKind::Cut) ? KEY_X : KEY_V;
    // Slight delay so the popup bar can dismiss before target window receives Ctrl+V/X.
    QTimer::singleShot(35, this, [this, key]() {
      if (isReady()) {
        emitCtrlKey(key);
      }
    });
  }
}

void EiKeyInjector::emitCtrlKey(uint32_t evdevKeyCode)
{
  if (!m_ei || !m_keyboard || !m_deviceReady) {
    return;
  }

  ei_device_keyboard_key(m_keyboard, KEY_LEFTCTRL, true);
  ei_device_frame(m_keyboard, ei_now(m_ei));
  ei_device_keyboard_key(m_keyboard, evdevKeyCode, true);
  ei_device_frame(m_keyboard, ei_now(m_ei));
  ei_device_keyboard_key(m_keyboard, evdevKeyCode, false);
  ei_device_frame(m_keyboard, ei_now(m_ei));
  ei_device_keyboard_key(m_keyboard, KEY_LEFTCTRL, false);
  ei_device_frame(m_keyboard, ei_now(m_ei));
}

void EiKeyInjector::teardownEi()
{
  if (m_notifier) {
    m_notifier->setEnabled(false);
    m_notifier->deleteLater();
    m_notifier = nullptr;
  }
  if (m_keyboard) {
    if (m_emulating) {
      ei_device_stop_emulating(m_keyboard);
    }
    ei_device_unref(m_keyboard);
    m_keyboard = nullptr;
  }
  if (m_seat) {
    ei_seat_unref(m_seat);
    m_seat = nullptr;
  }
  if (m_ei) {
    ei_unref(m_ei);
    m_ei = nullptr;
  }
  m_connecting = false;
  m_deviceReady = false;
  m_emulating = false;
}

void EiKeyInjector::failAndFallback(const QString &reason)
{
  m_connecting = false;
  m_pending.clear();
  Q_EMIT fallbackRequired(reason);
}
