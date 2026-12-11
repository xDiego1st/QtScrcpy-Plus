#ifndef COCOAMOUSETAP_H
#define COCOAMOUSETAP_H
#include <functional>
#include <QObject>
#include <QRect>

#include "mousetap.h"

struct MouseEventTapData;
class CocoaMouseTap
    : public QObject
    , public MouseTap
{
public:
    CocoaMouseTap(QObject *parent = Q_NULLPTR);
    virtual ~CocoaMouseTap();

    void initMouseEventTap() override;
    void quitMouseEventTap() override;
    void enableMouseEventTap(QRect rc, bool enabled) override;
    void setRelativeDeltaCallback(std::function<void(double, double)> cb) override;

private:
    MouseEventTapData *m_tapData = Q_NULLPTR;
};

#endif // COCOAMOUSETAP_H
