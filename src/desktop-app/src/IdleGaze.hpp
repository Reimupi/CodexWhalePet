#pragma once
#include <QPoint>
#include <QPointF>
#include <QRandomGenerator>

// Times are supplied by a monotonic clock so sleeping/occlusion is handled.
class IdleGaze final
{
public:
    bool update(const QPoint& cursor, qint64 nowMs, bool faceMode, QPointF& target)
    {
        if (!initialized_ || cursor != lastCursor_ || faceMode)
        {
            initialized_ = true;
            lastCursor_ = cursor;
            lastMoveMs_ = nowMs;
            nextChangeMs_ = 0;
            return false;
        }
        if (nowMs - lastMoveMs_ < 5000) return false;
        if (nextChangeMs_ == 0 || nowMs >= nextChangeMs_)
        {
            static const QPointF directions[] = {
                {-0.8, 0.0}, {0.8, 0.0}, {0.0, 0.7}, {0.0, -0.7},
                {-0.7, 0.55}, {0.7, 0.55}, {-0.7, -0.55}, {0.7, -0.55}
            };
            auto* random = QRandomGenerator::global();
            int direction = static_cast<int>(random->bounded(8U));
            if (direction == lastDirection_) direction = (direction + 1 + static_cast<int>(random->bounded(7U))) % 8;
            lastDirection_ = direction;
            target_ = directions[direction];
            nextChangeMs_ = nowMs + 2500 + static_cast<qint64>(random->bounded(2001U));
        }
        target = target_;
        return true;
    }
private:
    bool initialized_ = false;
    QPoint lastCursor_;
    QPointF target_;
    qint64 lastMoveMs_ = 0;
    qint64 nextChangeMs_ = 0;
    int lastDirection_ = -1;
};
