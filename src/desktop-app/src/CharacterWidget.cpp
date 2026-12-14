#if defined(WHALE_HAS_LIVE2D)
#include <GL/glew.h>
#endif

#include "CharacterWidget.hpp"

#if defined(WHALE_HAS_LIVE2D)
#include "live2d/Live2DScene.hpp"
#endif

#include <QCoreApplication>
#include <QApplication>
#include <QCursor>
#include <QEnterEvent>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QOpenGLContext>
#include <QScreen>

#include <algorithm>
#include <cmath>

namespace
{
int physicalPixels(const int logicalPixels, const qreal devicePixelRatio)
{
    return std::max(1, static_cast<int>(std::lround(logicalPixels * devicePixelRatio)));
}
}

CharacterWidget::CharacterWidget(QWidget* parent)
    : QOpenGLWidget(parent)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_AlwaysStackOnTop);
    setMouseTracking(true);
    setCursor(Qt::OpenHandCursor);
    setUpdateBehavior(QOpenGLWidget::NoPartialUpdate);
    gazeClock_.start();

    animationTimer_.setTimerType(Qt::PreciseTimer);
    animationTimer_.setInterval(16);
    connect(&animationTimer_, &QTimer::timeout, this, [this]() { update(); });
    animationTimer_.start();
    silhouetteTimer_.setInterval(250);
    connect(&silhouetteTimer_, &QTimer::timeout, this, &CharacterWidget::refreshSilhouette);
    silhouetteTimer_.start();

    dragReleaseTimer_.setTimerType(Qt::PreciseTimer);
    dragReleaseTimer_.setInterval(16);
    connect(&dragReleaseTimer_, &QTimer::timeout, this, [this]() {
        if (primaryDown_ && !(QGuiApplication::mouseButtons() & Qt::LeftButton))
        {
            primaryDown_ = false;
            dragReleaseTimer_.stop();
            setCursor(dragLocked_ ? Qt::ArrowCursor : Qt::OpenHandCursor);
            Q_EMIT primaryReleased();
        }
    });
}

CharacterWidget::~CharacterWidget()
{
    if (context())
        disconnect(context(), nullptr, this, nullptr);
    cleanupGL();
}

void CharacterWidget::cleanupGL()
{
#if defined(WHALE_HAS_LIVE2D)
    if (context())
    {
        makeCurrent();
        live2D_.reset();
        doneCurrent();
    }
#endif
}

void CharacterWidget::setCharacterPixmap(const QPixmap& pixmap)
{
    pixmap_ = pixmap;
    update();
}

void CharacterWidget::setActivity(const QString& activity)
{
    activity_ = activity;
#if defined(WHALE_HAS_LIVE2D)
    if (live2D_) {
        live2D_->setActivity(activity_);
        live2D_->setSpeaking(speaking_ || activity_ == QStringLiteral("working"));
    }
#endif
}

void CharacterWidget::reloadExpressions()
{
#if defined(WHALE_HAS_LIVE2D)
    if (live2D_) live2D_->reloadExpressions();
#endif
}

void CharacterWidget::previewExpressions(const QJsonArray& selected, bool enabled)
{
    expressionPreview_ = enabled;
    previewExpressions_ = selected;
#if defined(WHALE_HAS_LIVE2D)
    if (live2D_) live2D_->previewExpressions(selected, enabled);
#endif
}

void CharacterWidget::setFaceTracking(const QJsonObject& values, bool active)
{
    faceValues_ = values;
    faceActive_ = active;
#if defined(WHALE_HAS_LIVE2D)
    if (live2D_) live2D_->setFaceTracking(values, active);
#endif
}

void CharacterWidget::setFaceModeEnabled(bool enabled)
{
    faceModeEnabled_ = enabled;
    QPointF ignored;
    idleGaze_.update(QCursor::pos(), gazeClock_.elapsed(), true, ignored);
}

void CharacterWidget::setSpeaking(bool speaking)
{
    speaking_ = speaking;
#if defined(WHALE_HAS_LIVE2D)
    if (live2D_) live2D_->setSpeaking(speaking_ || activity_ == QStringLiteral("working"));
#endif
}

void CharacterWidget::setDragLocked(const bool locked)
{
    dragLocked_ = locked;
    primaryDown_ = false;
    dragReleaseTimer_.stop();
    setCursor(dragLocked_ ? Qt::ArrowCursor : Qt::OpenHandCursor);
}

void CharacterWidget::initializeGL()
{
#if defined(WHALE_HAS_LIVE2D)
    // Release resources while their owning context is still current, then
    // initializeGL will recreate them when Qt supplies a replacement context.
    connect(context(), &QOpenGLContext::aboutToBeDestroyed,
            this, &CharacterWidget::cleanupGL, Qt::DirectConnection);
    glewExperimental = GL_TRUE;
    if (glewInit() == GLEW_OK)
    {
        // GLEW may leave GL_INVALID_ENUM behind on a compatibility context.
        while (glGetError() != GL_NO_ERROR)
        {
        }

        live2D_ = std::make_unique<Live2DScene>();
        const qreal ratio = devicePixelRatioF();
        if (!live2D_->initialize(
                QCoreApplication::applicationDirPath()
                    + QStringLiteral("/Resources/WhaleMaid"),
                QStringLiteral("WhaleMaid-runtime-v1"),
                physicalPixels(width(), ratio),
                physicalPixels(height(), ratio)))
        {
            live2D_.reset();
        }
        if (live2D_) live2D_->setActivity(activity_);
        if (live2D_ && expressionPreview_) live2D_->previewExpressions(previewExpressions_, true);
        if (live2D_) live2D_->setFaceTracking(faceValues_, faceActive_);
        if (live2D_) live2D_->setSpeaking(speaking_ || activity_ == QStringLiteral("working"));
    }
#endif
}

void CharacterWidget::paintGL()
{
#if defined(WHALE_HAS_LIVE2D)
    if (live2D_)
    {
        const QPoint eyeCenter = mapToGlobal(QPoint(width() / 2, qRound(height() * 0.28)));
        const QPoint cursor = QCursor::pos();
        QScreen* screen = QGuiApplication::screenAt(eyeCenter);
        if (!screen) screen = QGuiApplication::primaryScreen();
        const QRect desktop = screen ? screen->virtualGeometry() : QRect(eyeCenter, QSize(1, 1));
        const float dx = static_cast<float>(cursor.x() - eyeCenter.x());
        const float dy = static_cast<float>(eyeCenter.y() - cursor.y());
        const float horizontalRange = std::max(static_cast<float>(width()) * 0.9F,
            static_cast<float>(dx < 0 ? eyeCenter.x() - desktop.left() : desktop.right() - eyeCenter.x()));
        const float verticalRange = std::max(static_cast<float>(height()) * 0.75F,
            static_cast<float>(dy > 0 ? eyeCenter.y() - desktop.top() : desktop.bottom() - eyeCenter.y()));
        const float pointerX = std::clamp(
            dx / std::max(1.0F, horizontalRange),
            -1.0F,
            1.0F);
        const float pointerY = std::clamp(
            dy / std::max(1.0F, verticalRange),
            -1.0F,
            1.0F);
        QPointF gaze;
        const bool wandering = idleGaze_.update(cursor, gazeClock_.elapsed(),
            faceModeEnabled_ || activity_ != QStringLiteral("idle") || speaking_, gaze);
        live2D_->setPointer(faceActive_ ? 0.0F : (wandering ? static_cast<float>(gaze.x()) : pointerX),
                            faceActive_ ? 0.0F : (wandering ? static_cast<float>(gaze.y()) : pointerY));

        const qreal ratio = devicePixelRatioF();
        live2D_->render(
            physicalPixels(width(), ratio),
            physicalPixels(height(), ratio));
        return;
    }
#endif

    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (pixmap_.isNull())
    {
        return;
    }

    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const QSize fitted = pixmap_.size().scaled(size(), Qt::KeepAspectRatio);
    const QRect target(
        (width() - fitted.width()) / 2,
        height() - fitted.height(),
        fitted.width(),
        fitted.height());
    painter.drawPixmap(target, pixmap_);
}

void CharacterWidget::resizeGL(const int width, const int height)
{
#if defined(WHALE_HAS_LIVE2D)
    if (live2D_)
    {
        const qreal ratio = devicePixelRatioF();
        live2D_->resize(
            physicalPixels(width, ratio),
            physicalPixels(height, ratio));
    }
#else
    Q_UNUSED(width)
    Q_UNUSED(height)
#endif
}

void CharacterWidget::enterEvent(QEnterEvent* event)
{
    Q_EMIT pointerEntered();
    QWidget::enterEvent(event);
}

void CharacterWidget::leaveEvent(QEvent* event)
{
    Q_EMIT pointerLeft();
    QWidget::leaveEvent(event);
}

void CharacterWidget::mouseMoveEvent(QMouseEvent* event)
{
    Q_EMIT pointerMoved(event->position());
    if (primaryDown_ && !dragged_
        && (event->globalPosition().toPoint() - pressPosition_).manhattanLength()
            >= QApplication::startDragDistance())
    {
        dragged_ = true;
        if (!dragLocked_)
        {
            setCursor(Qt::ClosedHandCursor);
            Q_EMIT primaryPressed(pressPosition_);
        }
    }
    if (primaryDown_ && dragged_ && !dragLocked_)
    {
        Q_EMIT primaryDragged(event->globalPosition().toPoint());
    }
    QWidget::mouseMoveEvent(event);
}

void CharacterWidget::mousePressEvent(QMouseEvent* event)
{
    if (!acceptsPointer(event->position().toPoint())) { event->ignore(); return; }
    if (event->button() == Qt::LeftButton)
    {
        primaryDown_ = true;
        dragged_ = false;
        pressPosition_ = event->globalPosition().toPoint();
        dragReleaseTimer_.start();
        event->accept();
        return;
    }

    if (event->button() == Qt::RightButton)
    {
        Q_EMIT contextMenuRequested(event->globalPosition().toPoint());
        event->accept();
        return;
    }

    QWidget::mousePressEvent(event);
}

QRegion CharacterWidget::insetSilhouette(const QImage& source)
{
    QRegion region;
    const QImage image = source.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < image.height(); ++y)
    {
        const auto* pixels = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        int start = -1;
        for (int x = 0; x <= image.width(); ++x)
        {
            const bool opaque = x < image.width() && qAlpha(pixels[x]) >= 160;
            if (opaque && start < 0) start = x;
            if (!opaque && start >= 0) { region += QRect(start, y, x - start, 1); start = -1; }
        }
    }
    // Erode two logical pixels on every side, without clipping the rendered model.
    const QRegion original = region;
    for (int dx : {-2, 0, 2}) for (int dy : {-2, 0, 2})
        region &= original.translated(dx, dy);
    return region;
}

void CharacterWidget::refreshSilhouette()
{
    if (!isVisible() || !isValid() || primaryDown_) return;
    const QImage frame = grabFramebuffer();
    if (frame.isNull()) return;
    silhouette_ = frame.scaled(size(), Qt::IgnoreAspectRatio, Qt::FastTransformation)
                      .convertToFormat(QImage::Format_ARGB32);
    inputRegion_ = insetSilhouette(silhouette_);
    visibleBounds_ = inputRegion_.boundingRect();
}

bool CharacterWidget::acceptsPointer(const QPoint& local) const
{
    return silhouette_.isNull() ? rect().contains(local) : inputRegion_.contains(local);
}

QRect CharacterWidget::visibleBand(int logicalHeight) const
{
    if (visibleBounds_.isEmpty()) return rect();
    // Use the silhouette in the panel's vertical band, not the wide transparent canvas.
    int left = silhouette_.width(), right = -1;
    const int top = std::max(0, visibleBounds_.top() - 2);
    const int bottom = std::min(silhouette_.height() - 1, top + logicalHeight);
    for (int y = top; y <= bottom; ++y)
    {
        const auto* pixels = reinterpret_cast<const QRgb*>(silhouette_.constScanLine(y));
        for (int x = 0; x < silhouette_.width(); ++x)
            if (qAlpha(pixels[x]) > 16) { left = std::min(left, x); right = std::max(right, x); }
    }
    return right < left ? visibleBounds_ : QRect(left, top, right-left+1, logicalHeight);
}

void CharacterWidget::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && primaryDown_)
    {
        primaryDown_ = false;
        dragReleaseTimer_.stop();
        setCursor(dragLocked_ ? Qt::ArrowCursor : Qt::OpenHandCursor);
        Q_EMIT primaryReleased();
        if (!dragged_ && (event->globalPosition().toPoint() - pressPosition_).manhattanLength()
            < QApplication::startDragDistance())
            Q_EMIT clicked();
        event->accept();
        return;
    }

    QWidget::mouseReleaseEvent(event);
}
