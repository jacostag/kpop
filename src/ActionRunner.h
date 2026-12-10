#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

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
  Q_INVOKABLE void reloadExtensions();

  static QString runBuiltinTransform(const QString &key, const QString &input);

Q_SIGNALS:
  void clipboardWritten(const QString &text);

private:
  void copyToClipboard(const QString &text);
  void triggerPasteShortcut() const;
  void triggerCutShortcut() const;
  void notifyUser(const QString &title, const QString &body) const;

  ConfigManager *m_config = nullptr;
  EiKeyInjector *m_keyInjector = nullptr;
};
