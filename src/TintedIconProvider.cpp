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
  // Expected format: "<iconName>/<rrggbb>" (e.g. "markdown/eff0f1")
  const QStringList parts = id.split(QLatin1Char('/'), Qt::SkipEmptyParts);
  const QString iconName = parts.isEmpty() ? QString() : parts.at(0);
  const QString colorStr = parts.size() >= 2 ? (QLatin1Char('#') + parts.at(1)) : QStringLiteral("#EFF0F1");

  const int w = requestedSize.width() > 0 ? requestedSize.width() : 32;
  const int h = requestedSize.height() > 0 ? requestedSize.height() : 32;
  const QSize targetSize(w, h);
  if (size) {
    *size = targetSize;
  }

  if (iconName.isEmpty()) {
    return QImage(targetSize, QImage::Format_ARGB32_Premultiplied);
  }

  const QString resPath = QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/%1.svg").arg(iconName);
  const QIcon icon(resPath);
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
