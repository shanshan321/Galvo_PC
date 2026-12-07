#ifndef GALVO_DRAWINGPAGE_H
#define GALVO_DRAWINGPAGE_H

#include "control/galvoprotocol.h"

#include <QWidget>

class DrawingControls;
class ElaComboBox;
class ElaPushButton;
class ElaToolButton;
class GalvoController;
class QFrame;
class TrajectoryPreview;

class DrawingPage : public QWidget
{
public:
    explicit DrawingPage(GalvoController& controller, QWidget* parent = nullptr);

private:
    QWidget* createToolbar();
    QFrame* createPreviewPanel();
    void refreshPorts();
    void generateTrajectory();
    void updateTrajectoryPreview();
    void updateDeviceControls();

    GalvoController& controller_;
    ElaComboBox* ports_;
    ElaToolButton* refresh_;
    ElaPushButton* connectButton_;
    ElaPushButton* stop_;
    ElaPushButton* scanPathButton_;
    TrajectoryPreview* preview_;
    DrawingControls* controls_;
    QVector<GalvoProtocol::Point> points_;
    GalvoProtocol::Point manualPoint_{GalvoProtocol::Center, GalvoProtocol::Center};
    bool positionPending_ = false;
    bool brightnessPending_ = false;
    bool laserPending_ = false;
    bool desiredLaser_ = false;
};

#endif // GALVO_DRAWINGPAGE_H
