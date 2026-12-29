#include "ActionRunner.h"

#include "ConfigManager.h"
#include "EiKeyInjector.h"

#include <QColor>
#include <QDateTime>
#include <QDesktopServices>
#include <QJsonDocument>
#include <QMimeData>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QTimer>
#include <QTimeZone>
#include <QUrl>

#include <KNotification>
#include <KSystemClipboard>

QString ActionRunner::resolveFreedesktopIconName(const QString &iconKey)
{
  if (iconKey == QStringLiteral("copy")) return QStringLiteral("edit-copy");
  if (iconKey == QStringLiteral("scissors")) return QStringLiteral("edit-cut");
  if (iconKey == QStringLiteral("clipboard-paste")) return QStringLiteral("edit-paste");
  if (iconKey == QStringLiteral("search")) return QStringLiteral("edit-find");
  if (iconKey == QStringLiteral("globe")) return QStringLiteral("internet-web-browser");
  if (iconKey == QStringLiteral("mail")) return QStringLiteral("mail-message-new");
  if (iconKey == QStringLiteral("palette")) return QStringLiteral("color-picker");
  if (iconKey == QStringLiteral("folder")) return QStringLiteral("system-file-manager");
  if (iconKey == QStringLiteral("arrow-up-a-z")) return QStringLiteral("format-text-uppercase");
  if (iconKey == QStringLiteral("arrow-down-a-z")) return QStringLiteral("format-text-lowercase");
  if (iconKey == QStringLiteral("type")) return QStringLiteral("format-text-capitalize");
  if (iconKey == QStringLiteral("code")) return QStringLiteral("kpop:markdown");
  if (iconKey == QStringLiteral("braces")) return QStringLiteral("application-json");
  if (iconKey == QStringLiteral("hash")) return QStringLiteral("kpop:count");
  if (iconKey == QStringLiteral("clock")) return QStringLiteral("clock");
  if (iconKey == QStringLiteral("command")) return QStringLiteral("system-run");
  if (iconKey == QStringLiteral("link")) return QStringLiteral("insert-link");
  if (iconKey == QStringLiteral("filter")) return QStringLiteral("view-filter");
  return QStringLiteral("application-x-executable");
}

QString ActionRunner::stripTrailingNewline(QString text)
{
  if (text.endsWith(QLatin1Char('\n'))) {
    text.chop(1);
    if (text.endsWith(QLatin1Char('\r'))) {
      text.chop(1);
    }
  }
  return text;
}

ActionRunner::ActionRunner(
  ConfigManager *configManager,
  EiKeyInjector *keyInjector,
  QObject *parent
)
  : QObject(parent)
  , m_config(configManager)
  , m_keyInjector(keyInjector)
{
  if (m_keyInjector) {
    connect(m_keyInjector, &EiKeyInjector::fallbackRequired, this, [this](const QString &reason) {
      const QString appName = m_config ? m_config->settings().appName : QStringLiteral("KPop");
      notifyUser(
        appName,
        QStringLiteral("Result copied to clipboard — press Ctrl+V (%1)").arg(reason)
      );
    });
  }
}

QVariantList ActionRunner::matchingActions(const QString &selectedText) const
{
  QVariantList result;
  if (!m_config) {
    return result;
  }

  const QString trimmed = selectedText.trimmed();

  for (const ExtensionEntry &entry : m_config->extensions()) {
    if (!entry.matchRegex.isEmpty()) {
      const QRegularExpression re(entry.matchRegex);
      if (!re.isValid() || !re.match(trimmed).hasMatch()) {
        continue;
      }
    }
    QVariantMap map;
    map.insert(QStringLiteral("id"), entry.id);
    map.insert(QStringLiteral("label"), entry.shortLabel);
    map.insert(QStringLiteral("name"), entry.name);
    map.insert(QStringLiteral("category"), entry.category);
    map.insert(QStringLiteral("iconKey"), entry.iconKey);
    map.insert(QStringLiteral("iconName"), resolveFreedesktopIconName(entry.iconKey));
    map.insert(QStringLiteral("iconOnly"), entry.iconOnly);
    map.insert(QStringLiteral("executionKind"), entry.executionKind);
    result.append(map);
  }
  return result;
}

QString ActionRunner::executeAction(const QString &actionId, const QString &selectedText)
{
  if (!m_config) {
    return QString();
  }

  for (const ExtensionEntry &entry : m_config->extensions()) {
    if (entry.id != actionId) {
      continue;
    }

    const QString trimmed = selectedText.trimmed();

    if (entry.executionKind == QStringLiteral("clipboard_copy")) {
      copyToClipboard(selectedText);
      return QStringLiteral("Copied");
    }

    if (entry.executionKind == QStringLiteral("clipboard_cut")) {
      copyToClipboard(selectedText);
      triggerCutShortcut();
      return QStringLiteral("Cut");
    }

    if (entry.executionKind == QStringLiteral("clipboard_paste")) {
      triggerPasteShortcut();
      return QStringLiteral("Pasted");
    }

    if (entry.executionKind == QStringLiteral("url")) {
      QString target = entry.payload;
      if (target == QStringLiteral("{{SEARCH_ENGINE}}")) {
        target = m_config->settings().searchEngineUrl;
      }
      target.replace(
        QStringLiteral("{{QUERY}}"),
        QString::fromUtf8(QUrl::toPercentEncoding(trimmed))
      );
      target.replace(QStringLiteral("{{TEXT}}"), trimmed);
      QDesktopServices::openUrl(QUrl(target));
      return QStringLiteral("Opened");
    }

    if (entry.executionKind == QStringLiteral("detector_path")) {
      QString expanded = trimmed;
      if (expanded.startsWith(QStringLiteral("~/"))) {
        expanded = QProcessEnvironment::systemEnvironment().value(QStringLiteral("HOME"))
          + expanded.mid(1);
      }
      QProcess::startDetached(QStringLiteral("dolphin"), {QStringLiteral("--select"), expanded});
      return QStringLiteral("Opened in Dolphin");
    }

    if (entry.executionKind == QStringLiteral("detector_color")) {
      const QColor c(trimmed);
      const QString hex = trimmed.toUpper();
      copyToClipboard(hex);
      const QString details = c.isValid()
        ? QStringLiteral("%1 · rgb(%2, %3, %4) copied to clipboard")
            .arg(hex)
            .arg(c.red())
            .arg(c.green())
            .arg(c.blue())
        : QStringLiteral("Copied %1 to clipboard").arg(hex);
      notifyUser(QStringLiteral("Hex Color Inspected"), details);
      return hex;
    }

    if (entry.executionKind == QStringLiteral("detector_timestamp")) {
      bool ok = false;
      const qint64 raw = trimmed.toLongLong(&ok);
      if (!ok) {
        return QString();
      }
      const bool isMillis = trimmed.size() >= 13;
      const QDateTime dtUtc = isMillis
        ? QDateTime::fromMSecsSinceEpoch(raw, QTimeZone::UTC)
        : QDateTime::fromSecsSinceEpoch(raw, QTimeZone::UTC);
      if (!dtUtc.isValid()) {
        return QString();
      }
      const QString localStr = dtUtc.toLocalTime().toString(Qt::ISODate);
      const QString utcStr = dtUtc.toString(Qt::ISODate);
      copyToClipboard(localStr);
      notifyUser(
        QStringLiteral("Unix Timestamp Converted"),
        QStringLiteral("Local: %1\nUTC: %2\n(Copied local time to clipboard)")
          .arg(localStr, utcStr)
      );
      return localStr;
    }

    if (entry.executionKind == QStringLiteral("word_count")) {
      const int words = trimmed.split(
        QRegularExpression(QStringLiteral("\\s+")),
        Qt::SkipEmptyParts
      ).size();
      const int lines = selectedText.isEmpty() ? 0 : selectedText.count(QLatin1Char('\n')) + 1;
      return QStringLiteral("%1w · %2c · %3L")
        .arg(words)
        .arg(selectedText.size())
        .arg(lines);
    }

    if (entry.executionKind == QStringLiteral("transform")) {
      const QString out = runBuiltinTransform(entry.payload, selectedText);
      copyToClipboard(out);
      if (entry.outputBehavior == QStringLiteral("replace")) {
        triggerPasteShortcut();
      }
      return out;
    }

    if (entry.executionKind == QStringLiteral("shell")
        || entry.executionKind == QStringLiteral("krunner")) {
      auto *proc = new QProcess(this);
      QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
      env.insert(QStringLiteral("KPOP_TEXT"), selectedText);
      proc->setProcessEnvironment(env);

      const QString cmd = entry.payload;
      const QString actionName = entry.name;
      const QString outputBehavior = entry.outputBehavior;
      auto *timeout = new QTimer(proc);
      timeout->setSingleShot(true);
      connect(timeout, &QTimer::timeout, this, [this, proc, actionName]() {
        if (proc->state() != QProcess::NotRunning) {
          proc->setProperty("kpopTimedOut", true);
          proc->kill();
          notifyUser(QStringLiteral("%1 failed").arg(actionName), QStringLiteral("Timed out after 30s"));
        }
      });

      connect(
        proc,
        &QProcess::finished,
        this,
        [this, proc, timeout, actionName, outputBehavior](int exitCode, QProcess::ExitStatus exitStatus) {
          timeout->stop();
          const bool timedOut = proc->property("kpopTimedOut").toBool();
          const QString stdoutText = stripTrailingNewline(QString::fromUtf8(proc->readAllStandardOutput()));
          const QString stderrText = QString::fromUtf8(proc->readAllStandardError()).trimmed();
          proc->deleteLater();
          if (timedOut) {
            return;
          }

          if (exitStatus != QProcess::NormalExit || exitCode != 0) {
            const QString msg = stderrText.isEmpty()
              ? QStringLiteral("Command exited with status %1").arg(exitCode)
              : stderrText;
            notifyUser(QStringLiteral("%1 failed").arg(actionName), msg);
            return;
          }

          if (!stdoutText.isEmpty()
              && (outputBehavior == QStringLiteral("copy")
                  || outputBehavior == QStringLiteral("replace"))) {
            copyToClipboard(stdoutText);
            if (outputBehavior == QStringLiteral("replace")) {
              triggerPasteShortcut();
            }
          } else if (!stdoutText.isEmpty() && outputBehavior == QStringLiteral("notify")) {
            notifyUser(actionName, stdoutText);
          }
        }
      );
      connect(proc, &QProcess::errorOccurred, this, [this, proc, timeout, actionName](QProcess::ProcessError err) {
        if (err == QProcess::FailedToStart) {
          timeout->stop();
          notifyUser(QStringLiteral("%1 failed").arg(actionName), proc->errorString());
          proc->deleteLater();
        }
      });

      proc->start(QStringLiteral("/bin/bash"), {QStringLiteral("-c"), cmd});
      timeout->start(30000);
      return QStringLiteral("Running");
    }
  }

  return QString();
}

QVariantMap ActionRunner::testCustomAction(
  const QString &matchRegex,
  const QString &executionKind,
  const QString &payload,
  const QString &sampleText
) const
{
  QVariantMap res;
  const QString trimmedSample = sampleText.trimmed();
  const QString trimmedRegex = matchRegex.trimmed();
  if (trimmedRegex.isEmpty()) {
    res.insert(QStringLiteral("regexValid"), true);
    res.insert(QStringLiteral("regexMatched"), true);
  } else {
    const QRegularExpression re(trimmedRegex);
    res.insert(QStringLiteral("regexValid"), re.isValid());
    res.insert(QStringLiteral("regexMatched"), re.isValid() && re.match(trimmedSample).hasMatch());
  }

  if (executionKind == QStringLiteral("url")) {
    QString target = payload;
    if (target == QStringLiteral("{{SEARCH_ENGINE}}") && m_config) {
      target = m_config->settings().searchEngineUrl;
    }
    target.replace(QStringLiteral("{{QUERY}}"), QString::fromUtf8(QUrl::toPercentEncoding(trimmedSample)));
    target.replace(QStringLiteral("{{TEXT}}"), trimmedSample);
    res.insert(QStringLiteral("ok"), true);
    res.insert(QStringLiteral("stdout"), target);
    res.insert(QStringLiteral("stderr"), QString());
    return res;
  }

  QProcess proc;
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert(QStringLiteral("KPOP_TEXT"), sampleText);
  proc.setProcessEnvironment(env);
  proc.start(QStringLiteral("/bin/bash"), {QStringLiteral("-c"), payload});
  if (!proc.waitForFinished(2000)) {
    proc.kill();
    res.insert(QStringLiteral("ok"), false);
    res.insert(QStringLiteral("stdout"), QString());
    res.insert(QStringLiteral("stderr"), QStringLiteral("Timed out after 2s"));
    return res;
  }
  const int code = proc.exitCode();
  const bool ok = (proc.exitStatus() == QProcess::NormalExit && code == 0);
  res.insert(QStringLiteral("ok"), ok);
  res.insert(QStringLiteral("exitCode"), code);
  res.insert(QStringLiteral("stdout"), stripTrailingNewline(QString::fromUtf8(proc.readAllStandardOutput())));
  res.insert(QStringLiteral("stderr"), QString::fromUtf8(proc.readAllStandardError()).trimmed());
  return res;
}

void ActionRunner::copyToClipboard(const QString &text)
{
  Q_EMIT clipboardWritten(text);
  auto *clipboard = KSystemClipboard::instance();
  if (!clipboard) {
    return;
  }
  auto *mime = new QMimeData();
  mime->setText(text);
  clipboard->setMimeData(mime, QClipboard::Clipboard);
}

void ActionRunner::triggerPasteShortcut() const
{
  const QString backend = m_config ? m_config->settings().pasteBackend : QStringLiteral("libei");
  const QString appName = m_config ? m_config->settings().appName : QStringLiteral("KPop");

  if (backend == QStringLiteral("libei") && m_keyInjector) {
    m_keyInjector->sendPaste();
    return;
  }

  if (backend == QStringLiteral("ydotool")) {
    QProcess::startDetached(
      QStringLiteral("ydotool"),
      {QStringLiteral("key"), QStringLiteral("29:1"), QStringLiteral("47:1"),
       QStringLiteral("47:0"), QStringLiteral("29:0")}
    );
    return;
  }

  notifyUser(appName, QStringLiteral("Result copied to clipboard — press Ctrl+V to paste."));
}

void ActionRunner::triggerCutShortcut() const
{
  const QString backend = m_config ? m_config->settings().pasteBackend : QStringLiteral("libei");
  const QString appName = m_config ? m_config->settings().appName : QStringLiteral("KPop");

  if (backend == QStringLiteral("libei") && m_keyInjector) {
    m_keyInjector->sendCut();
    return;
  }

  if (backend == QStringLiteral("ydotool")) {
    QProcess::startDetached(
      QStringLiteral("ydotool"),
      {QStringLiteral("key"), QStringLiteral("29:1"), QStringLiteral("45:1"),
       QStringLiteral("45:0"), QStringLiteral("29:0")}
    );
    return;
  }

  notifyUser(appName, QStringLiteral("Copied to clipboard — press Ctrl+X to cut."));
}

void ActionRunner::notifyUser(const QString &title, const QString &body) const
{
  KNotification::event(
    KNotification::Notification,
    title,
    body,
    QStringLiteral("org.kde.kpop")
  );
}

QString ActionRunner::runBuiltinTransform(const QString &key, const QString &input)
{
  if (key == QStringLiteral("uppercase")) {
    return input.toUpper();
  }
  if (key == QStringLiteral("lowercase")) {
    return input.toLower();
  }
  if (key == QStringLiteral("titlecase")) {
    QStringList words = input.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    for (QString &w : words) {
      if (!w.isEmpty()) {
        w[0] = w[0].toUpper();
      }
    }
    return words.join(QLatin1Char(' '));
  }
  if (key == QStringLiteral("camelcase")) {
    const QStringList parts = input.split(
      QRegularExpression(QStringLiteral("[\\s_-]+")),
      Qt::SkipEmptyParts
    );
    QString out;
    for (qsizetype i = 0; i < parts.size(); ++i) {
      QString p = parts.at(i).toLower();
      if (i > 0 && !p.isEmpty()) {
        p[0] = p[0].toUpper();
      }
      out.append(p);
    }
    return out;
  }
  if (key == QStringLiteral("markdown_code")) {
    return input.contains(QLatin1Char('\n'))
      ? QStringLiteral("```\n%1\n```").arg(input)
      : QStringLiteral("`%1`").arg(input);
  }
  if (key == QStringLiteral("json_pretty")) {
    const QJsonDocument doc = QJsonDocument::fromJson(input.toUtf8());
    return doc.isNull() ? input : QString::fromUtf8(doc.toJson(QJsonDocument::Indented)).trimmed();
  }
  if (key == QStringLiteral("json_minify")) {
    const QJsonDocument doc = QJsonDocument::fromJson(input.toUtf8());
    return doc.isNull() ? input : QString::fromUtf8(doc.toJson(QJsonDocument::Compact)).trimmed();
  }
  if (key == QStringLiteral("url_encode")) {
    return QString::fromUtf8(QUrl::toPercentEncoding(input));
  }
  if (key == QStringLiteral("url_decode")) {
    return QUrl::fromPercentEncoding(input.toUtf8());
  }
  return input;
}
