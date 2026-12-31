#ifndef GALVO_SCANORIENTATIONTOOLBAR_H
#define GALVO_SCANORIENTATIONTOOLBAR_H

#include "control/scanorientation.h"

#include <QWidget>

class ElaText;

class ScanOrientationToolbar : public QWidget
{
    Q_OBJECT
public:
    explicit ScanOrientationToolbar(QWidget* parent = nullptr);
    const ScanOrientation& orientation() const;

signals:
    void orientationChanged();

private:
    void rotate(int quarterTurns);
    void updateRotationLabel();

    ScanOrientation orientation_;
    ElaText* rotationLabel_;
};

#endif // GALVO_SCANORIENTATIONTOOLBAR_H
