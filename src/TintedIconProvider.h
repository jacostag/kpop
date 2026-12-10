#pragma once

#include <QQuickImageProvider>

class TintedIconProvider : public QQuickImageProvider
{
public:
  TintedIconProvider();

  QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
};
