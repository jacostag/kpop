#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

class ConfigManager;
class EiKeyInjector;

class ActionRunner : public QObject
{
  Q_OBJECT

public:
  explicit ActionRunner(
    ConfigManager *configManager,
    EiKeyInjector *keyInjector = nullptr,
    QObject *parent = nullptr
  );

  Q_INVOKABLE QVariantList matchingActions(const QString &selectedText) const;
  Q_INVOKABLE QString executeAction(const QString &actionId, const QString &selectedText);
  Q_INVOKABLE QVariantMap testCustomAction(
    const QString &matchRegex,
    const QString &executionKind,
    const QString &payload,
    const QString &sampleText
  ) const;

  static QString runBuiltinTransform(const QString &key, const QString &input);
  static QString resolveFreedesktopIconName(const QString &iconKey);

Q_SIGNALS:
  void clipboardWritten(const QString &text);

private:
  static QString stripTrailingNewline(QString text);
  void copyToClipboard(const QString &text);
  void triggerPasteShortcut() const;
  void triggerCutShortcut() const;
  void notifyUser(const QString &title, const QString &body) const;

  ConfigManager *m_config = nullptr;
  EiKeyInjector *m_keyInjector = nullptr;
};
