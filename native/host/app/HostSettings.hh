// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// QSettings("mPainter", ...) uses NativeFormat on macOS, which ignores
// QSettings::setPath and writes ~/Library/Preferences. Tests, offscreen
// acceptance and helpers must never share that file with the user's editor.
#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <memory>
namespace bts {
inline bool isolate_host_settings()
{
  if (QStandardPaths::isTestModeEnabled())
    return true;
  if (QGuiApplication::instance() &&
      QGuiApplication::platformName() == QLatin1String("offscreen"))
    return true;
  if (!QCoreApplication::instance())
    return true;
  return QCoreApplication::applicationName() != QLatin1String("mpainter") ||
         QCoreApplication::organizationName() != QLatin1String("Mattias Lind");
}
inline QString isolated_host_settings_path(const char *application)
{
  const auto dir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
  QDir().mkpath(dir);
  return QDir(dir).filePath(QStringLiteral("mpainter-%1.ini").arg(QLatin1String(application)));
}
inline std::unique_ptr<QSettings> host_settings(const char *application)
{
  if (isolate_host_settings())
    return std::make_unique<QSettings>(isolated_host_settings_path(application),
                                       QSettings::IniFormat);
  return std::make_unique<QSettings>(QStringLiteral("mPainter"),
                                     QString::fromLatin1(application));
}
}  // namespace bts
