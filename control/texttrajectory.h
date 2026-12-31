#ifndef GALVO_TEXTTRAJECTORY_H
#define GALVO_TEXTTRAJECTORY_H

#include <QPointF>
#include <QString>
#include <QVector>

enum class TextStyle { Automatic, SingleLine, Outline };

struct TextPaths
{
    QVector<QVector<QPointF>> strokes;
    QString error;
};

TextPaths buildTextPaths(const QString& text, TextStyle style, int spacingPercent);

#endif // GALVO_TEXTTRAJECTORY_H
