#pragma once

#include <QObject>
#include <QQueue>
#include <QSocketNotifier>
#include <QString>
#include <QVariantMap>

struct ei;
struct ei_device;
struct ei_seat;

class EiKeyInjector : public QObject
{
  Q_OBJECT

public:
  enum class ShortcutKind {
    Paste,
    Cut,
  };
  Q_ENUM(ShortcutKind)

  explicit EiKeyInjector(QObject *parent = nullptr);
  ~EiKeyInjector() override;

  void sendPaste();
  void sendCut();
  bool isReady() const;

Q_SIGNALS:
  void readyChanged(bool ready);
  void fallbackRequired(const QString &reason);

private Q_SLOTS:
  void onPortalCreateSessionResponse(uint response, const QVariantMap &results);
  void onPortalSelectDevicesResponse(uint response, const QVariantMap &results);
  void onPortalStartResponse(uint response, const QVariantMap &results);
  void onEiReadable();

private:
  void ensureConnected();
  void beginPortalSession();
  void callSelectDevices();
  void callStartSession();
  void callConnectToEis();
  void setupEiFromFd(int fd);
  void teardownEi();
  void flushPending();
  void emitCtrlKey(uint32_t evdevKeyCode);
  void failAndFallback(const QString &reason);

  QString tokenFilePath() const;
  QString loadRestoreToken() const;
  void saveRestoreToken(const QString &token) const;
  QString nextHandleToken(const QString &prefix);
  QString expectedRequestPath(const QString &token) const;

  struct ei *m_ei = nullptr;
  struct ei_seat *m_seat = nullptr;
  struct ei_device *m_keyboard = nullptr;
  QSocketNotifier *m_notifier = nullptr;
  bool m_connecting = false;
  bool m_deviceReady = false;
  bool m_emulating = false;
  uint32_t m_sequence = 0;
  int m_tokenCounter = 0;
  QString m_sessionHandle;
  QQueue<ShortcutKind> m_pending;
};
