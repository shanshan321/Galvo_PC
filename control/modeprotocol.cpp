#include "modeprotocol.h"
#include "galvoprotocol.h"
#include <QtEndian>
#include <QDataStream>
#include <QIODevice>
#include <cmath>
#include <algorithm>

namespace ModeProtocol {
QByteArray request(quint8 command, quint8 sequence, const QByteArray& data)
{
    if (data.size() > 16) return {};
    QByteArray frame = QByteArray::fromHex("fffffd01");
    frame.append(char(command)).append(char(sequence)).append(data.leftJustified(16,0));
    const auto crc = GalvoProtocol::checksum(QByteArrayView(frame).sliced(2));
    frame.append(char(crc >> 8)).append(char(crc));
    return frame;
}

QList<QByteArray> Receiver::accept(const QByteArray& bytes)
{
    static const QByteArray header = QByteArray::fromHex("fffffd81");
    QList<QByteArray> frames;
    buffer_.append(bytes);
    while (true) {
        const auto start = buffer_.indexOf(header);
        if (start < 0) {
            buffer_ = buffer_.right(3);
            break;
        }
        buffer_.remove(0,start);
        if (buffer_.size() < 40) break;
        if (GalvoProtocol::checksum(QByteArrayView(buffer_).sliced(2,36))
                != qFromBigEndian<quint16>(buffer_.constData()+38)) {
            buffer_.remove(0,1);
            continue;
        }
        frames.append(buffer_.left(40));
        buffer_.remove(0,40);
    }
    return frames;
}

Feedback decode(const QByteArray& frame)
{
    auto word = [&](int i){ return qFromBigEndian<quint16>(frame.constData()+i); };
    return {quint8(frame[7]), quint8(frame[8]), quint8(frame[9]),
            QPointF(word(10)/128., word(12)/128.), QPoint(word(14),word(16)), frame[19] == 1};
}

bool Telemetry::fresh(Time now) const
{
    return received != Time{} && now-received <= std::chrono::milliseconds(100);
}

Telemetry decodeTelemetry(const QByteArray& frame, Time received)
{
    Telemetry t;
    if (frame[21]!=1 || frame[6]!=0 || (frame[4]!=0 && frame[4]!=Status)) return t;
    t.received = received;
    t.online = frame[9] & 0x10;
    const auto x = qFromBigEndian<quint16>(frame.constData()+22);
    const auto y = qFromBigEndian<quint16>(frame.constData()+24);
    if (t.online && (frame[9]&0x20) && x<51200 && y<51200)
        t.centroid = QPointF(x/128.,y/128.);
    t.number = quint8(frame[26]);
    if (t.online && quint8(frame[27])!=0xff) t.dbm = -int(quint8(frame[27]));
    t.count = qFromBigEndian<quint32>(frame.constData()+28);
    t.failures = qFromBigEndian<quint32>(frame.constData()+32);
    t.gaps = qFromBigEndian<quint16>(frame.constData()+36);
    return t;
}

static constexpr std::array sizes{400,128,64};

Request setWindow(QRect rect)
{
    const auto tier = std::find(sizes.begin(),sizes.end(),rect.width());
    if (tier==sizes.end() || rect.width()!=rect.height() || rect.x()%4
        || !QRect(0,0,400,400).contains(rect)) return {Window,{}};
    QByteArray data;
    QDataStream out(&data,QIODevice::WriteOnly);
    out << quint8(tier-sizes.begin()) << quint16(rect.x()) << quint16(rect.y());
    return {Window,data};
}

WindowSnapshot decodeWindow(const QByteArray& frame, Time received)
{
    WindowSnapshot w;
    w.received = received;
    const auto tier = quint8(frame[22]);
    if ((frame[21]&1) && tier<sizes.size()) {
        const QRect rect(qFromBigEndian<quint16>(frame.constData()+23),
                         qFromBigEndian<quint16>(frame.constData()+25),sizes[tier],sizes[tier]);
        if (!setWindow(rect).data.isEmpty()) w.rect = rect;
    }
    if (frame[21]&2) {
        w.command = quint8(frame[27]);
        w.result = quint8(frame[28]);
        w.fps = qFromBigEndian<quint16>(frame.constData()+29);
    }
    w.windowCount = qFromBigEndian<quint32>(frame.constData()+31);
    w.commandCount = qFromBigEndian<quint16>(frame.constData()+35);
    return w;
}

Packet parse(const QByteArray& frame, Time received)
{
    Packet packet{frame,received,decode(frame),{},{}};
    if (frame[4]==0 || frame[4]==Status)
        packet.sample = decodeTelemetry(frame,received);
    if ((frame[4]==Read || frame[4]==Window) && frame[20]==Window && !frame[6])
        packet.window = decodeWindow(frame,received);
    return packet;
}

bool Confirmation::matches(const WindowSnapshot& current) const
{
    if (before.rect.isEmpty() || before.fps<0 || current.received<before.received) return false;
    const quint32 windows = current.windowCount-before.windowCount;
    const quint16 replies = current.commandCount-before.commandCount;
    return current.received <= deadline && current.rect == requested && current.fps>=0
        && current.command==0xe5 && current.result==0xaa
        && windows>0 && windows<0x80000000u && replies>0 && replies<0x8000;
}

template<class T>
static QByteArray encode(const T& values)
{
    QByteArray data;
    QDataStream stream(&data,QIODevice::WriteOnly);
    stream.setFloatingPointPrecision(QDataStream::SinglePrecision);
    for (auto v : values) stream << v;
    return data;
}

Request target(QPointF position)
{
    auto code = [](double v){return quint16(qBound(0,qRound(v*128),51199));};
    return {Target,encode(std::array{code(position.x()),code(position.y())})};
}

bool Parameters::valid() const
{
    for (auto v : pi) if (!std::isfinite(v) || v < 0) return false;
    for (auto v : matrix) if (!std::isfinite(v)) return false;
    return limits[0]<limits[1] && limits[2]<limits[3]
        && double(matrix[0])*matrix[3] != double(matrix[1])*matrix[2];
}

QList<Request> Parameters::writes() const
{
    return {{PI,encode(pi)}, {Limits,encode(limits)}, {Matrix,encode(matrix)}};
}

void Parameters::load(int group, const QByteArray& data)
{
    QDataStream stream(data);
    stream.setFloatingPointPrecision(QDataStream::SinglePrecision);
    if (group == Limits) {
        for (auto& v : limits) stream >> v;
    } else if (group == PI || group == Matrix) {
        for (auto& v : (group == PI ? pi : matrix)) stream >> v;
    }
}
}
