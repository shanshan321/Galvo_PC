#pragma once
#include <QByteArray>
#include <QList>
#include <QPointF>
#include <array>
#include <QRect>
#include <optional>
#include <chrono>

namespace ModeProtocol {
enum Mode { Unknown = -1, Idle, Draw, Aim, Track };
enum Command { Status = 1, Switch, Target, Run, PI, Limits, Matrix, Read = 9, Window = 10 };
struct Request {
    Command command;
    QByteArray data{};
};
struct Parameters {
    std::array<float,4> pi{};
    std::array<quint16,4> limits{0,65535,0,65535};
    std::array<float,4> matrix{1,0,0,1};
    bool valid() const;
    QList<Request> writes() const;
    void load(int group, const QByteArray& data);
};
struct Feedback {
    int mode = Unknown;
    int state = -1;
    int flags = 0;
    QPointF target;
    QPoint dac;
    bool synchronized = false;
};
using Clock = std::chrono::steady_clock;
using Time = Clock::time_point;
struct Telemetry {
    Time received{};
    std::optional<QPointF> centroid;
    std::optional<int> dbm;
    quint32 count = 0;
    quint32 failures = 0;
    quint16 gaps = 0;
    quint8 number = 0;
    bool online = false;
    bool fresh(Time now) const;
};
struct WindowSnapshot {
    QRect rect;
    int fps = -1;
    quint8 command = 0;
    quint8 result = 0;
    quint32 windowCount = 0;
    quint16 commandCount = 0;
    Time received{};
};
Request setWindow(QRect rect);
WindowSnapshot decodeWindow(const QByteArray& frame, Time received);
Telemetry decodeTelemetry(const QByteArray& frame, Time received);
struct Packet {
    QByteArray frame;
    Time received;
    Feedback feedback;
    Telemetry sample;
    WindowSnapshot window;
};
Packet parse(const QByteArray& frame, Time received);

struct Confirmation {
    QRect requested;
    WindowSnapshot before;
    Time deadline;
    bool matches(const WindowSnapshot& current) const;
};
Feedback decode(const QByteArray& frame);
Request target(QPointF position);
QByteArray request(quint8 command, quint8 sequence, const QByteArray& data = {});
class Receiver {
public:
    QList<QByteArray> accept(const QByteArray& bytes);
private:
    QByteArray buffer_;
};
}
