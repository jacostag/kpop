#pragma once

#include <QObject>
#include <QString>

class QNetworkAccessManager;

class UpdateChecker : public QObject
{
  Q_OBJECT
  Q_PROPERTY(QString currentVersion READ currentVersion CONSTANT)
  Q_PROPERTY(bool checking READ checking NOTIFY stateChanged)
  Q_PROPERTY(QString status READ status NOTIFY stateChanged)
  Q_PROPERTY(QString latestVersion READ latestVersion NOTIFY stateChanged)
  Q_PROPERTY(QString releaseUrl READ releaseUrl NOTIFY stateChanged)
  Q_PROPERTY(QString message READ message NOTIFY stateChanged)

public:
  explicit UpdateChecker(QObject *parent = nullptr);

  QString currentVersion() const;
  bool checking() const { return m_checking; }
  QString status() const { return m_status; }
  QString latestVersion() const { return m_latestVersion; }
  QString releaseUrl() const { return m_releaseUrl; }
  QString message() const { return m_message; }

  Q_INVOKABLE void checkForUpdates();
  Q_INVOKABLE bool openReleasePage() const;

  static bool isNewerVersion(const QString &latestTag, const QString &currentVersion);

Q_SIGNALS:
  void stateChanged();

private:
  QNetworkAccessManager *m_nam = nullptr;
  bool m_checking = false;
  QString m_status = QStringLiteral("idle");
  QString m_latestVersion;
  QString m_releaseUrl;
  QString m_message;
};
