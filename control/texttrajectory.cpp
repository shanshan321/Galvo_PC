#include "texttrajectory.h"

#include <QFont>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QHash>
#include <QPainterPath>
#include <QRectF>

#include <limits>
#include <utility>

namespace {
using Strokes = QVector<QVector<QPointF>>;

// Each pair of digits is one vertex on a 6 by 8 grid, with Y down.
// Spaces separate pen strokes within a glyph.
const QHash<QChar, QByteArray>& singleLineGlyphs()
{
    static const QHash<QChar, QByteArray> glyphs{
        {'0', "106062665818060210"}, {'1', "12203038"},
        {'2', "0210506263540868"}, {'3', "0210506264345466581806"},
        {'4', "500555 5058"}, {'5', "6000045466580806"},
        {'6', "501002061858665604"}, {'7', "006028"},
        {'8', "341311204051533415061858665534"}, {'9', "64140402105062665818"},
        {'A', "083068 1555"}, {'B', "080050625404 0454665808"},
        {'C', "6250100206185866"}, {'D', "08004062664808"},
        {'E', "60000868 0454"}, {'F', "600008 0454"},
        {'G', "625010020618586644"}, {'H', "0008 6068 0464"},
        {'I', "1060 3038 1868"}, {'J', "306066581806"},
        {'K', "0008 600468"}, {'L', "000868"},
        {'M', "0800346068"}, {'N', "08006860"},
        {'O', "106062665818060210"}, {'P', "080050625404"},
        {'Q', "106062665818060210 4468"}, {'R', "080050625404 3468"},
        {'S', "62501002035366581806"}, {'T', "0060 3038"},
        {'U', "000618586660"}, {'V', "003860"},
        {'W', "0018345860"}, {'X', "0068 6008"},
        {'Y', "003460 3438"}, {'Z', "00600868"},
        {'-', "1454"}, {'+', "1454 3236"}, {'.', "3738"}, {':', "3233 3738"},
        {'!', "3035 3738"}, {'?', "02105062635435 3738"}, {'/', "0860"},
    };
    return glyphs;
}

Strokes vectorStrokes(const QStringList& lines, double spacing)
{
    Strokes result;
    const auto& glyphs = singleLineGlyphs();
    for (qsizetype line = 0; line < lines.size(); ++line) {
        double x = 0;
        for (QChar character : lines[line]) {
            const auto glyph = glyphs.constFind(character.toUpper());
            if (glyph == glyphs.cend()) {
                x += 4 + spacing;
                continue;
            }
            for (const auto& stroke : glyph.value().split(' ')) {
                QVector<QPointF> vertices;
                for (qsizetype i = 0; i < stroke.size(); i += 2) {
                    vertices.append({x + (stroke[i] - '0'), line * 11.0 + (stroke[i + 1] - '0')});
                }
                result.append(std::move(vertices));
            }
            x += 7 + spacing;
        }
    }
    return result;
}

Strokes outlineStrokes(const QStringList& lines, int spacingPercent)
{
    QFont font = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    font.setPixelSize(64);
    font.setLetterSpacing(QFont::PercentageSpacing, spacingPercent);
    const QFontMetricsF metrics(font);
    QPainterPath glyphs;
    for (qsizetype line = 0; line < lines.size(); ++line) {
        glyphs.addText(QPointF(0, line * metrics.lineSpacing()), font, lines[line]);
    }

    Strokes strokes;
    for (const auto& polygon : glyphs.toSubpathPolygons()) {
        QVector<QPointF> stroke;
        for (const auto& point : polygon) {
            if (stroke.isEmpty() || stroke.last() != point) {
                stroke.append(point);
            }
        }
        if (stroke.size() >= 2) {
            strokes.append(std::move(stroke));
        }
    }
    return strokes;
}
}

TextPaths buildTextPaths(const QString& text, TextStyle style, int spacingPercent)
{
    if (text.trimmed().isEmpty()) {
        return {{}, QStringLiteral("请输入要绘制的文字")};
    }
    if (text.size() > 256) {
        return {{}, QStringLiteral("文字过长，请缩短后再生成")};
    }

    bool supported = true;
    for (QChar character : text) {
        if (!character.isSpace() && !singleLineGlyphs().contains(character.toUpper())) {
            supported = false;
            break;
        }
    }
    if (style == TextStyle::SingleLine && !supported) {
        return {{}, QStringLiteral("单线字支持英文字母、数字和常用符号，请为其他文字选择轮廓字")};
    }

    QString expanded = text;
    expanded.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    expanded.replace(QChar('\r'), QChar('\n'));
    expanded.replace(QChar('\t'), QStringLiteral("    "));
    const auto lines = expanded.split(QChar('\n'));
    const bool useOutlines = style == TextStyle::Outline || !supported;
    TextPaths result;
    result.strokes = useOutlines ? outlineStrokes(lines, spacingPercent)
                                : vectorStrokes(lines, (spacingPercent - 100) * 0.07);
    if (result.strokes.isEmpty()) {
        result.error = QStringLiteral("没有可绘制的字形");
        return result;
    }

    double left = std::numeric_limits<double>::infinity();
    double top = left;
    double right = -left;
    double bottom = -top;
    for (const auto& stroke : result.strokes) {
        for (const auto& point : stroke) {
            left = qMin(left, point.x());
            right = qMax(right, point.x());
            top = qMin(top, point.y());
            bottom = qMax(bottom, point.y());
        }
    }
    const QRectF bounds(QPointF(left, top), QPointF(right, bottom));
    const auto origin = bounds.center();
    const double extent = qMax(bounds.width(), bounds.height());
    if (extent <= 0) {
        return {{}, QStringLiteral("没有可绘制的字形")};
    }
    const double scale = 2.0 / extent;
    for (auto& stroke : result.strokes) {
        for (auto& point : stroke) {
            point = QPointF(point.x() - origin.x(), origin.y() - point.y()) * scale;
        }
    }
    return result;
}
