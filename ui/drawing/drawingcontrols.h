#ifndef GALVO_DRAWINGCONTROLS_H
#define GALVO_DRAWINGCONTROLS_H

#include <QFrame>

enum class TextStyle;

class ElaText;
class ElaComboBox;
class ElaPushButton;
class ElaSlider;
class ElaSpinBox;
class ElaToggleSwitch;
class ElaPlainTextEdit;

class DrawingControls : public QFrame
{
    Q_OBJECT

public:
    explicit DrawingControls(QWidget* parent = nullptr);

    void setTargetPosition(quint16 x, quint16 y);
    int drawingMode() const;
    QString drawingText() const;
    TextStyle textStyle() const;
    int textSpacing() const;
    bool closedStroke() const;
    int onDelay() const;
    int offDelay() const;
    int startHold() const;
    int endHold() const;
    void setStrokeDelaysEnabled(bool enabled);
    void setStrokeStatus(const QString& text);
    void adjustBrightness(int delta);
    void toggleLaser();
    int patternIndex() const;
    int targetFps() const;
    int rotationRpm() const;
    int amplitudePercent() const;
    int brightnessPercent() const;
    void setDeviceState(bool connected, bool busy, bool laserEnabled, bool hasTrajectory);

signals:
    void coordinateRequested(quint16 x, quint16 y);
    void scanParametersChanged();
    void examplePatternSelected(bool selected);
    void drawingModeChanged(int mode);
    void drawingTextChanged();
    void strokeCleared();
    void strokeUndoRequested();
    void strokeOptionsChanged();
    void keyboardInputChanged(bool keyboard);
    void generateRequested();
    void scanRequested();
    void laserRequested(bool enabled);
    void brightnessChanged(int percent);

private:
    ElaSpinBox* xCoordinate_;
    ElaSpinBox* yCoordinate_;
    ElaSpinBox* startHold_;
    ElaSpinBox* endHold_;
    ElaSpinBox* onDelay_;
    ElaSpinBox* offDelay_;
    ElaText* strokeStatus_;
    ElaPushButton* closeStroke_;
    ElaComboBox* drawingType_;
    ElaPlainTextEdit* textInput_;
    ElaComboBox* textStyle_;
    ElaSpinBox* textSpacing_;
    ElaComboBox* pattern_;
    ElaSpinBox* targetFps_;
    ElaSpinBox* rotationRpm_;
    ElaSpinBox* amplitude_;
    ElaSlider* brightness_;
    ElaToggleSwitch* laserSwitch_;
    ElaPushButton* send_;
};

#endif // GALVO_DRAWINGCONTROLS_H
