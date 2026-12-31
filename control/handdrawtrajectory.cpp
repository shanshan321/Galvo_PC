#include "handdrawtrajectory.h"

#include <QHash>
#include <QLineF>
#include <QtMath>

#include <algorithm>
#include <limits>
#include <utility>

namespace {
using Stroke = QVector<QPointF>;

GalvoProtocol::Point toPoint(QPointF point, double radius, bool laserOn)
{
    return {GalvoProtocol::axisCode(point.x() * radius),
            GalvoProtocol::axisCode(point.y() * radius), laserOn};
}

struct Link
{
    int destination;
    int edge;
    bool reversed;
};

QVector<Stroke> joinStrokes(const QVector<Stroke>& strokes, double radius)
{
    QVector<Stroke> valid;
    for (const auto& stroke : strokes) {
        if (stroke.size() >= 2) {
            valid.append(stroke);
        }
    }
    if (valid.size() < 2) {
        return valid;
    }

    // Endpoint equality is based on the coordinates the DAC will actually receive.
    QHash<quint32, int> vertices;
    QVector<QVector<Link>> links(1);
    const auto vertexFor = [&](QPointF endpoint) {
        const auto point = toPoint(endpoint, radius, false);
        const quint32 key = (quint32(point.x) << 16) | point.y;
        const auto found = vertices.constFind(key);
        if (found != vertices.cend()) {
            return found.value();
        }
        const int vertex = int(links.size());
        vertices.insert(key, vertex);
        links.append(QVector<Link>{});
        return vertex;
    };
    for (int edge = 0; edge < valid.size(); ++edge) {
        const int from = vertexFor(valid[edge].first());
        const int to = vertexFor(valid[edge].last());
        links[from].append({to, edge, false});
        links[to].append({from, edge, true});
    }

    // Join odd-degree vertices to a virtual vertex, then split each Euler tour
    // there. This covers every drawn stroke with as few continuous paths as possible.
    constexpr int virtualVertex = 0;
    const int realEdgeCount = int(valid.size());
    int edgeCount = realEdgeCount;
    for (int vertex = 1; vertex < links.size(); ++vertex) {
        if (links[vertex].size() % 2 != 0) {
            links[virtualVertex].append({vertex, edgeCount, false});
            links[vertex].append({virtualVertex, edgeCount, true});
            ++edgeCount;
        }
    }

    QVector<Stroke> paths;
    QVector<bool> used(edgeCount, false);
    for (int start = 0; start < links.size(); ++start) {
        QVector<Link> stack{{start, -1, false}};
        QVector<Link> tour;
        while (!stack.isEmpty()) {
            auto& outgoing = links[stack.last().destination];
            while (!outgoing.isEmpty() && used[outgoing.last().edge]) {
                outgoing.removeLast();
            }
            if (outgoing.isEmpty()) {
                tour.append(stack.takeLast());
            } else {
                const auto link = outgoing.takeLast();
                used[link.edge] = true;
                stack.append(link);
            }
        }

        Stroke path;
        for (auto link = tour.crbegin() + 1; link != tour.crend(); ++link) {
            if (link->edge >= realEdgeCount) {
                if (!path.isEmpty()) {
                    paths.append(std::exchange(path, Stroke{}));
                }
                continue;
            }
            const auto& stroke = valid[link->edge];
            // The outgoing stroke already shares its first coordinate with the path.
            const qsizetype first = path.isEmpty() ? 0 : 1;
            for (qsizetype i = first; i < stroke.size(); ++i) {
                path.append(stroke[link->reversed ? stroke.size() - 1 - i : i]);
            }
        }
        if (!path.isEmpty()) {
            paths.append(std::move(path));
        }
    }
    return paths;
}

void orderByTravel(QVector<Stroke>& paths)
{
    for (qsizetype next = 1; next < paths.size(); ++next) {
        const QPointF from = paths[next - 1].last();
        qsizetype nearest = next;
        bool reverse = false;
        double distance = std::numeric_limits<double>::infinity();
        for (qsizetype candidate = next; candidate < paths.size(); ++candidate) {
            const double toStart = QLineF(from, paths[candidate].first()).length();
            const double toEnd = QLineF(from, paths[candidate].last()).length();
            if (qMin(toStart, toEnd) < distance) {
                nearest = candidate;
                reverse = toEnd < toStart;
                distance = qMin(toStart, toEnd);
            }
        }
        paths.swapItemsAt(next, nearest);
        if (reverse) {
            std::reverse(paths[next].begin(), paths[next].end());
        }
    }
}

struct Leg
{
    Stroke vertices;
    QVector<double> distances;
    bool laserOn;
    int startHold = 0;
    int endHold = 0;
    int minimumSteps = 1;
};
}

HandDrawTrajectory buildHandDrawTrajectory(const QVector<QVector<QPointF>>& strokes,
                                           int pointBudget, int amplitude, bool closed,
                                           int startHold, int endHold, bool preserveVertices)
{
    using namespace GalvoProtocol;
    if (pointBudget < 2 || pointBudget > MaxPointsPerFrame) {
        return {};
    }

    const double radius = FullScaleOffset * qBound(1, amplitude, 100) / 100.0;
    auto paths = joinStrokes(strokes, radius);
    HandDrawTrajectory result;
    result.pathCount = int(paths.size());
    if (paths.isEmpty()) {
        return result;
    }

    const bool gated = paths.size() > 1;
    if (closed) {
        for (auto& path : paths) {
            if (path.first() != path.last()) {
                path.append(path.first());
            }
        }
    }
    orderByTravel(paths);
    const bool retrace = !gated && paths.first().first() != paths.first().last();

    QVector<Leg> legs;
    for (qsizetype i = 0; i < paths.size(); ++i) {
        const auto& path = paths[i];
        const bool loop = path.first() == path.last();
        const int minimumSteps = preserveVertices ? int(path.size() - 1) : (loop ? 3 : 1);
        legs.append({path, {}, true, startHold, endHold, minimumSteps});
        if (gated) {
            legs.append({{path.last(), paths[(i + 1) % paths.size()].first()}, {}, false});
        }
    }

    double totalLength = 0;
    int minimumPoints = gated ? 1 : 0;
    for (auto& leg : legs) {
        leg.distances.append(0);
        for (qsizetype i = 1; i < leg.vertices.size(); ++i) {
            leg.distances.append(leg.distances.last() + QLineF(leg.vertices[i - 1], leg.vertices[i]).length());
        }
        totalLength += leg.distances.last();
        minimumPoints += (retrace ? 2 : 1) * leg.minimumSteps + leg.startHold + leg.endHold;
    }

    const int pointCount = qMax(pointBudget, minimumPoints);
    if (pointCount > MaxPointsPerFrame || totalLength <= 0) {
        return result;
    }

    // The dwell samples use the frame's existing time budget whenever they fit.
    const int extra = pointCount - minimumPoints;
    result.points.reserve(pointCount);
    double cumulativeLength = 0;
    int allocated = 0;
    for (qsizetype index = 0; index < legs.size(); ++index) {
        const auto& leg = legs[index];
        const double length = leg.distances.last();
        cumulativeLength += length;
        const int cumulativeExtra = index + 1 == legs.size()
            ? extra : qRound(extra * cumulativeLength / totalLength);
        const int steps = leg.minimumSteps + (retrace ? extra / 2 : cumulativeExtra - allocated);
        allocated = cumulativeExtra;

        const auto first = toPoint(leg.vertices.first(), radius, leg.laserOn);
        for (int i = 0; i < leg.startHold; ++i) {
            result.points.append(first);
        }
        if (preserveVertices && leg.laserOn) {
            // Keep glyph corners and narrow details even when the frame is close to its point budget.
            const int spareSteps = steps - leg.minimumSteps;
            int allotted = 0;
            for (qsizetype vertex = 1; vertex < leg.vertices.size(); ++vertex) {
                const int throughVertex = vertex == leg.vertices.size() - 1
                    ? spareSteps : (length > 0 ? qRound(spareSteps * leg.distances[vertex] / length) : 0);
                const int segmentSteps = 1 + throughVertex - allotted;
                allotted = throughVertex;
                const auto from = leg.vertices[vertex - 1];
                const auto delta = leg.vertices[vertex] - from;
                for (int i = 0; i < segmentSteps; ++i) {
                    result.points.append(toPoint(from + delta * (double(i) / segmentSteps), radius, true));
                }
            }
        } else {
            qsizetype segment = 1;
            for (int i = 0; i < steps; ++i) {
                const double distance = length * i / steps;
                while (segment < leg.vertices.size() - 1 && leg.distances[segment] <= distance) {
                    ++segment;
                }
                const double span = leg.distances[segment] - leg.distances[segment - 1];
                const double fraction = span > 0 ? (distance - leg.distances[segment - 1]) / span : 0;
                const QPointF point = leg.vertices[segment - 1] * (1 - fraction) + leg.vertices[segment] * fraction;
                result.points.append(toPoint(point, radius, leg.laserOn));
            }
        }
        const auto last = toPoint(leg.vertices.last(), radius, leg.laserOn);
        for (int i = 0; i < leg.endHold; ++i) {
            result.points.append(last);
        }
        if (retrace) {
            // Replay the same samples backwards to avoid drawing a new return line.
            result.points.append(last);
            for (int i = steps - 1; i > 0; --i) {
                result.points.append(result.points.at(leg.startHold + i));
            }
            if (extra % 2 != 0) {
                result.points.append(first);
            }
        }
    }
    if (gated) {
        // The firmware always blanks the last-to-first segment.
        auto last = result.points.first();
        last.laserOn = false;
        result.points.append(last);
    }
    return result;
}
