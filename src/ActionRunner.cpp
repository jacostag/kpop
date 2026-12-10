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
#include <QTimeZone>
#include <QUrl>

#include <KNotification>
#include <KSystemClipboard>

namespace {
QString resolveFreedesktopIconName(const QString &iconKey)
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
      QProcess proc;
      QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
      env.insert(QStringLiteral("KPOP_TEXT"), selectedText);
      proc.setProcessEnvironment(env);

      QString cmd = entry.payload;
      cmd.replace(QStringLiteral("{{TEXT}}"), trimmed);
      proc.start(QStringLiteral("/bin/bash"), {QStringLiteral("-c"), cmd});
      proc.waitForFinished(4000);
      const QString stdoutText = QString::fromUtf8(proc.readAllStandardOutput()).trimmed();

      if (!stdoutText.isEmpty()
          && (entry.outputBehavior == QStringLiteral("copy")
              || entry.outputBehavior == QStringLiteral("replace"))) {
        copyToClipboard(stdoutText);
        if (entry.outputBehavior == QStringLiteral("replace")) {
          triggerPasteShortcut();
        }
      } else if (!stdoutText.isEmpty() && entry.outputBehavior == QStringLiteral("notify")) {
        notifyUser(entry.name, stdoutText);
      }
      return stdoutText.isEmpty() ? QStringLiteral("Done") : stdoutText;
    }
  }

  return QString();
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
    QStringLiteral("edit-select-text")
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
