// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Measures how long the EEVEE viewport takes to settle after New and after an orbit,
// by redrawing the real viewport until consecutive frames stop changing. The result
// shows the cost of the viewport sample count: frames to settle, time to settle, and
// the frame rate while samples accumulate.
#include "ViewportCapture.hh"
#include "ViewportDemoCapture.hh"
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>
#include <cmath>
#include <functional>

namespace bts {

class EeveeConvergenceDemo final : public QObject {
 public:
  EeveeConvergenceDemo(QWidget *workspace,
                       QWidget *viewport,
                       QString directory,
                       QString mesh,
                       int resolution,
                       std::function<QJsonObject()> state)
      : QObject(workspace),
        workspace_(workspace),
        viewport_(viewport),
        directory_(std::move(directory)),
        mesh_(std::move(mesh)),
        resolution_(resolution),
        state_(std::move(state))
  {
    QDir().mkpath(directory_);
    connect(&timer_, &QTimer::timeout, this, [this] { advance(); });
    timer_.start(1000);
  }

 private:
  // Frames whose mean channel change stays below this are treated as settled.
  static constexpr double SettledDifference = .02;
  static constexpr int SettledFrames = 4;
  static constexpr qint64 TimeoutMs = 30000;

  void advance()
  {
    switch (step_++) {
      case 0: {
        for (auto *action : workspace_->findChildren<QAction *>())
          if (action->text() == "&New…") {
            action->trigger();
            return;
          }
        qFatal("EEVEE convergence: New action missing");
      }
      case 1: {
        QDialog *dialog = nullptr;
        for (auto *candidate : workspace_->findChildren<QDialog *>())
          if (candidate->findChild<QLineEdit *>("meshPath"))
            dialog = candidate;
        if (!dialog)
          qFatal("EEVEE convergence: New dialog missing");
        dialog->findChild<QLineEdit *>("meshPath")->setText(mesh_);
        auto *size = dialog->findChild<QComboBox *>("documentResolution");
        size->setCurrentIndex(size->findData(resolution_));
        dialog->findChild<QPushButton *>("createProject")->click();
        return;
      }
      case 2:
        if (!state_()["has_document"].toBool())
          qFatal("EEVEE convergence: New did not create a document");
        if (auto *add = workspace_->findChild<QToolButton *>("addFillLayer"))
          add->click();
        // Let imports, shader compiles and the first layer composite finish first.
        timer_.setInterval(4000);
        return;
      case 3:
        timer_.stop();
        results_.append(measure("after-new"));
        orbit();
        results_.append(measure("after-orbit"));
        finish();
        return;
      default:
        return;
    }
  }

  void mouse(QEvent::Type type, QPointF p, Qt::MouseButton button, Qt::MouseButtons buttons)
  {
    QMouseEvent event(
        type, p, viewport_->mapToGlobal(p.toPoint()), button, buttons, Qt::AltModifier);
    QApplication::sendEvent(viewport_, &event);
  }

  void orbit()
  {
    const QPointF start(viewport_->width() * .5, viewport_->height() * .5);
    mouse(QEvent::MouseButtonPress, start, Qt::LeftButton, Qt::LeftButton);
    for (int i = 1; i <= 10; ++i) {
      mouse(QEvent::MouseMove, start + QPointF(i * 6, i * 2), Qt::NoButton, Qt::LeftButton);
      QCoreApplication::processEvents();
    }
    mouse(QEvent::MouseButtonRelease, start + QPointF(60, 20), Qt::LeftButton, Qt::NoButton);
    QCoreApplication::processEvents();
  }

  QImage frame()
  {
    viewport_->repaint();
    QCoreApplication::processEvents();
    return capture_viewport_framebuffer(viewport_).convertToFormat(QImage::Format_RGB32);
  }

  static double difference(const QImage &a, const QImage &b)
  {
    if (a.size() != b.size() || a.isNull())
      return 255;
    double sum = 0;
    qint64 count = 0;
    for (int y = 0; y < a.height(); y += 2) {
      const auto *pa = reinterpret_cast<const QRgb *>(a.constScanLine(y));
      const auto *pb = reinterpret_cast<const QRgb *>(b.constScanLine(y));
      for (int x = 0; x < a.width(); x += 2) {
        sum += std::abs(qRed(pa[x]) - qRed(pb[x])) + std::abs(qGreen(pa[x]) - qGreen(pb[x])) +
               std::abs(qBlue(pa[x]) - qBlue(pb[x]));
        count += 3;
      }
    }
    return count ? sum / count : 0;
  }

  QJsonObject measure(const QString &name)
  {
    QElapsedTimer clock;
    clock.start();
    QImage first = frame(), previous = first;
    first.save(directory_ + "/" + name + "-first.png");
    int frames = 1, calm = 0;
    qint64 settled_ms = -1;
    int settled_frames = -1;
    QJsonArray changes;
    while (clock.elapsed() < TimeoutMs) {
      const QImage next = frame();
      ++frames;
      const double change = difference(previous, next);
      if (changes.size() < 200)
        changes.append(change);
      previous = next;
      calm = change < SettledDifference ? calm + 1 : 0;
      if (calm == SettledFrames) {
        settled_frames = frames - SettledFrames;
        settled_ms = clock.elapsed();
        break;
      }
    }
    const qint64 total_ms = clock.elapsed();
    previous.save(directory_ + "/" + name + "-settled.png");
    return QJsonObject{{"stage", name},
                       {"frames_to_settle", settled_frames},
                       {"ms_to_settle", settled_ms},
                       {"frames_drawn", frames},
                       {"total_ms", total_ms},
                       {"fps_while_sampling", total_ms > 0 ? frames * 1000.0 / total_ms : 0.0},
                       {"first_to_settled_difference", difference(first, previous)},
                       {"frame_changes", changes}};
  }

  void finish()
  {
    capture_demo_window(workspace_, viewport_).save(directory_ + "/settled-window.png");
    QFile file(directory_ + "/eevee-convergence.json");
    if (!file.open(QIODevice::WriteOnly))
      qFatal("EEVEE convergence output missing");
    file.write(QJsonDocument(QJsonObject{{"resolution", resolution_},
                                         {"viewport_width", viewport_->width()},
                                         {"viewport_height", viewport_->height()},
                                         {"settled_difference", SettledDifference},
                                         {"settled_frames", SettledFrames},
                                         {"measurements", results_}})
                   .toJson());
    file.close();
    QTimer::singleShot(100, qApp, &QCoreApplication::quit);
  }

  QWidget *workspace_, *viewport_;
  QString directory_, mesh_;
  int resolution_;
  std::function<QJsonObject()> state_;
  QTimer timer_;
  int step_ = 0;
  QJsonArray results_;
};

}  // namespace bts
