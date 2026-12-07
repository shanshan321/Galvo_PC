#ifndef GALVO_DRAWINGCONTROLS_H
#define GALVO_DRAWINGCONTROLS_H

#include <QFrame>

class ElaComboBox;
class ElaPushButton;
class ElaSlider;
class ElaSpinBox;
class ElaToggleSwitch;

class DrawingControls : public QFrame
{
    Q_OBJECT

public:
    explicit DrawingControls(QWidget* parent = nullptr);

    int drawingMode() const;
    bool closedStroke() const;
    void adjustBrightness(int delta);
    void toggleLaser();
    int patternIndex() const;
    int targetFps() const;
    int amplitudePercent() const;
    int brightnessPercent() const;
    void setDeviceState(bool connected, bool busy, bool laserEnabled, bool hasTrajectory);

signals:
    void scanParametersChanged();
    void examplePatternSelected(bool selected);
    void drawingModeChanged(int mode);
    void strokeCleared();
    void strokeOptionsChanged();
    void keyboardInputChanged(bool keyboard);
    void generateRequested();
    void scanRequested();
    void laserRequested(bool enabled);
    void brightnessChanged(int percent);

private:
    ElaPushButton* closeStroke_;
    ElaComboBox* drawingType_;
    ElaComboBox* pattern_;
    ElaSpinBox* targetFps_;
    ElaSpinBox* amplitude_;
    ElaSlider* brightness_;
    ElaToggleSwitch* laserSwitch_;
    ElaPushButton* send_;
};

#endif // GALVO_DRAWINGCONTROLS_H
