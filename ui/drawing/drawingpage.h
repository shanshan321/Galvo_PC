#ifndef GALVO_DRAWINGPAGE_H
#define GALVO_DRAWINGPAGE_H

#include "control/galvoprotocol.h"

#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>

class QStackedWidget;
class DrawingControls;
class ElaComboBox;
class ElaPushButton;
class ElaToolButton;
class ElaText;
class GalvoController;
class QFrame;
class TrajectoryPreview;
class ScanOrientationToolbar;

class DrawingPage : public QWidget
{
public:
    explicit DrawingPage(GalvoController& controller, QWidget* parent = nullptr);

    void requestMode(int mode);
private:
    void displayMode(int mode);
    QStackedWidget* pages_;
    ElaText* modeTitle_;
    ElaPushButton* stopTracking_;
    QWidget* createToolbar();
    QFrame* createPreviewPanel();
    void refreshPorts();
    void generateTrajectory();
    void updateTrajectoryPreview();
    void updatePreviewMetrics();
    void startCubePreview();
    void updateCubePreview();
    void updateDeviceControls();

    GalvoController& controller_;
    ElaComboBox* ports_;
    ElaToolButton* refresh_;
    ElaPushButton* connectButton_;
    ElaPushButton* stop_;
    ElaPushButton* scanPathButton_;
    ElaText* pointCount_;
    ElaText* estimatedFps_;
    TrajectoryPreview* preview_;
    ScanOrientationToolbar* orientationToolbar_;
    DrawingControls* controls_;
    QVector<GalvoProtocol::Point> points_;
    int pathCount_ = 0;
    QTimer cubePreviewTimer_;
    QElapsedTimer cubePreviewClock_;
    int displayedCubePose_ = -1;
    int cubePoseCount_ = 0;
    GalvoProtocol::Point manualPoint_{GalvoProtocol::Center, GalvoProtocol::Center};
    bool positionPending_ = false;
    bool brightnessPending_ = false;
    bool laserPending_ = false;
    bool desiredLaser_ = false;
};

#endif // GALVO_DRAWINGPAGE_H
