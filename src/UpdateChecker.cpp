#include "UpdateChecker.h"

#include <algorithm>

#include <QDesktopServices>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

#ifndef KPOP_VERSION
#define KPOP_VERSION "0.0.0"
#endif

namespace {
constexpr const char *kLatestReleaseApiUrl =
  "https://api.github.com/repos/jacostag/kpop/releases/latest";

QString normalizeVersion(const QString &raw)
{
  QString v = raw.trimmed();
  if (v.startsWith(QLatin1Char('v')) || v.startsWith(QLatin1Char('V'))) {
    v.remove(0, 1);
  }
  const qsizetype dash = v.indexOf(QLatin1Char('-'));
  if (dash >= 0) {
    v.truncate(dash);
  }
  const qsizetype plus = v.indexOf(QLatin1Char('+'));
  if (plus >= 0) {
    v.truncate(plus);
  }
  return v.trimmed();
}

QList<int> parseVersionParts(const QString &raw)
{
  QList<int> out;
  const QStringList parts = normalizeVersion(raw).split(QLatin1Char('.'), Qt::SkipEmptyParts);
  for (const QString &p : parts) {
    bool ok = false;
    const int n = p.toInt(&ok);
    out.append(ok ? n : 0);
  }
  return out;
}
}

UpdateChecker::UpdateChecker(QObject *parent)
  : QObject(parent)
{
}

QString UpdateChecker::currentVersion() const
{
  return QStringLiteral(KPOP_VERSION);
}

bool UpdateChecker::isNewerVersion(const QString &latestTag, const QString &currentVersion)
{
  const QList<int> latest = parseVersionParts(latestTag);
  const QList<int> current = parseVersionParts(currentVersion);
  if (latest.isEmpty()) {
    return false;
  }
  const qsizetype count = std::max(latest.size(), current.size());
  for (qsizetype i = 0; i < count; ++i) {
    const int l = i < latest.size() ? latest.at(i) : 0;
    const int c = i < current.size() ? current.at(i) : 0;
    if (l != c) {
      return l > c;
    }
  }
  return false;
}

void UpdateChecker::checkForUpdates()
{
  if (m_checking) {
    return;
  }
  if (!m_nam) {
    m_nam = new QNetworkAccessManager(this);
  }

  m_checking = true;
  m_status = QStringLiteral("checking");
  m_latestVersion.clear();
  m_releaseUrl.clear();
  m_message = QStringLiteral("Checking GitHub releases…");
  Q_EMIT stateChanged();

  QNetworkRequest req{QUrl(QString::fromLatin1(kLatestReleaseApiUrl))};
  req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("KPop/%1").arg(currentVersion()));
  req.setRawHeader("Accept", "application/vnd.github+json");
  req.setTransferTimeout(10000);

  QNetworkReply *reply = m_nam->get(req);
  connect(reply, &QNetworkReply::finished, this, [this, reply]() {
    reply->deleteLater();
    m_checking = false;

    if (reply->error() != QNetworkReply::NoError) {
      m_status = QStringLiteral("error");
      m_message = QStringLiteral("Could not check for updates: %1").arg(reply->errorString());
      Q_EMIT stateChanged();
      return;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
    if (!doc.isObject()) {
      m_status = QStringLiteral("error");
      m_message = QStringLiteral("Unexpected response from GitHub releases API.");
      Q_EMIT stateChanged();
      return;
    }

    const QJsonObject obj = doc.object();
    const QString tagName = obj.value(QStringLiteral("tag_name")).toString().trimmed();
    const QString htmlUrl = obj.value(QStringLiteral("html_url")).toString().trimmed();
    if (tagName.isEmpty()) {
      m_status = QStringLiteral("error");
      m_message = QStringLiteral("No published release found on GitHub.");
      Q_EMIT stateChanged();
      return;
    }

    m_latestVersion = normalizeVersion(tagName);
    if (htmlUrl.startsWith(QStringLiteral("https://github.com/"))) {
      m_releaseUrl = htmlUrl;
    } else {
      m_releaseUrl = QStringLiteral("https://github.com/jacostag/kpop/releases/latest");
    }

    if (isNewerVersion(tagName, currentVersion())) {
      m_status = QStringLiteral("update-available");
      m_message = QStringLiteral("Update available: v%1 (installed: v%2).")
        .arg(m_latestVersion, currentVersion());
    } else {
      m_status = QStringLiteral("up-to-date");
      m_message = QStringLiteral("KPop v%1 is up to date.").arg(currentVersion());
    }
    Q_EMIT stateChanged();
  });
}

bool UpdateChecker::openReleasePage() const
{
  if (!m_releaseUrl.startsWith(QStringLiteral("https://github.com/"))) {
    return false;
  }
  return QDesktopServices::openUrl(QUrl(m_releaseUrl));
}
