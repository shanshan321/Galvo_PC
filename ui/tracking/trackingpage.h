#pragma once
#include <QWidget>


class GalvoController;
class TrackingPage : public QWidget
{
public:
    TrackingPage(GalvoController& controller, QWidget* parent);
};
