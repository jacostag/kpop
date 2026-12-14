#include "TintedIconProvider.h"

#include <QColor>
#include <QIcon>
#include <QPainter>

TintedIconProvider::TintedIconProvider()
  : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage TintedIconProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
  // Supported formats:
  //   "<bundledName>/<rrggbb>"        -> :/qt/qml/org/kde/kpop/qml/icons/<bundledName>.svg
  //   "theme/<iconName>/<rrggbb>"     -> QIcon::fromTheme(<iconName>)
  const QStringList parts = id.split(QLatin1Char('/'), Qt::SkipEmptyParts);
  const bool fromTheme = (parts.size() >= 2 && parts.at(0) == QStringLiteral("theme"));
  const QString iconName = fromTheme
    ? parts.at(1)
    : (parts.isEmpty() ? QString() : parts.at(0));
  const int colorIdx = fromTheme ? 2 : 1;
  const QString colorStr = (parts.size() > colorIdx)
    ? (QLatin1Char('#') + parts.at(colorIdx))
    : QStringLiteral("#EFF0F1");

  const int w = requestedSize.width() > 0 ? requestedSize.width() : 32;
  const int h = requestedSize.height() > 0 ? requestedSize.height() : 32;
  const QSize targetSize(w, h);
  if (size) {
    *size = targetSize;
  }

  if (iconName.isEmpty()) {
    QImage empty(targetSize, QImage::Format_ARGB32_Premultiplied);
    empty.fill(Qt::transparent);
    return empty;
  }

  const QIcon icon = fromTheme
    ? QIcon::fromTheme(iconName)
    : QIcon(QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/%1.svg").arg(iconName));
  QImage img = icon.pixmap(targetSize).toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
  if (img.isNull()) {
    QImage empty(targetSize, QImage::Format_ARGB32_Premultiplied);
    empty.fill(Qt::transparent);
    return empty;
  }

  const QColor tint(colorStr);
  if (tint.isValid()) {
    QPainter p(&img);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(img.rect(), tint);
  }
  return img;
}
