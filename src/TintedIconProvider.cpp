#include "TintedIconProvider.h"

#include <QColor>
#include <QDir>
#include <QIcon>
#include <QPainter>
#include <QStandardPaths>

namespace {
void ensureIconThemeReady()
{
  QStringList paths = QIcon::themeSearchPaths();
  bool changed = false;
  const QStringList dataDirs = QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation);
  for (const QString &base : dataDirs) {
    const QString iconsDir = base + QStringLiteral("/icons");
    if (QDir(iconsDir).exists() && !paths.contains(iconsDir)) {
      paths.append(iconsDir);
      changed = true;
    }
  }
  if (changed) {
    QIcon::setThemeSearchPaths(paths);
  }
  if (QIcon::themeName().isEmpty()) {
    QIcon::setThemeName(QStringLiteral("breeze"));
  }
  if (QIcon::fallbackThemeName().isEmpty()) {
    QIcon::setFallbackThemeName(QStringLiteral("breeze"));
  }
}
}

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

  QImage img(targetSize, QImage::Format_ARGB32_Premultiplied);
  img.fill(Qt::transparent);

  if (iconName.isEmpty()) {
    return img;
  }

  if (fromTheme) {
    ensureIconThemeReady();
  }

  const QIcon icon = fromTheme
    ? QIcon::fromTheme(iconName)
    : QIcon(QStringLiteral(":/qt/qml/org/kde/kpop/qml/icons/%1.svg").arg(iconName));
  if (icon.isNull()) {
    return img;
  }

  {
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    icon.paint(&p, QRect(QPoint(0, 0), targetSize), Qt::AlignCenter);

    const QColor tint(colorStr);
    if (tint.isValid()) {
      p.setCompositionMode(QPainter::CompositionMode_SourceIn);
      p.fillRect(img.rect(), tint);
    }
  }
  return img;
}
