#include "trackingpage.h"
#include "control/galvocontroller.h"
#include "ElaText.h"
#include "ElaCheckBox.h"
#include "ElaTheme.h"
#include "ElaDoubleSpinBox.h"
#include "ElaSpinBox.h"
#include "ElaPushButton.h"
#include "ElaComboBox.h"
#include "ElaScrollArea.h"
#include <QBoxLayout>
#include <QGridLayout>
#include <QPainter>
#include <QLineEdit>
#include <QSettings>
#include <QSignalBlocker>
#include <QMouseEvent>

namespace {
const QColor gold("#ffc548"), cyan("#39ded6");

class ParameterBox : public ElaDoubleSpinBox {
public:
    explicit ParameterBox(QWidget* parent) : ElaDoubleSpinBox(parent)
    {
        const auto updateColor = [this, baseStyle = lineEdit()->styleSheet()](ElaThemeType::ThemeMode mode) {
            lineEdit()->setStyleSheet(baseStyle + QStringLiteral("color: %1;")
                .arg(ElaThemeColor(mode, BasicText).name()));
        };
        updateColor(eTheme->getThemeMode());
        connect(eTheme, &ElaTheme::themeModeChanged, this, updateColor);
    }

    QString textFromValue(double value) const override {
        return locale().toString(value,'g',9);
    }
};

class Sensor : public QWidget {
public:
    bool swapAxes = false;
    QPointF oriented(QPointF point) const {
        return swapAxes ? QPointF(point.y(),point.x()) : point;
    }
    bool preview = true;
    QRect viewport() const {
        if (preview) return draft;
        return actual.isEmpty() ? QRect(0,0,400,400) : actual;
    }
    // Window settings use the upper left, the target uses full-frame bottom-right coordinates.
    QPoint targetOrigin() const {
        const QRect window = viewport();
        return {400-window.x()-window.width(),400-window.y()-window.height()};
    }
    bool containsLocal(QPointF point) const {
        const int side = viewport().width();
        return point.x()>=0 && point.y()>=0 && point.x()<side && point.y()<side;
    }
    QRect actual;
    QRect draft{0,0,400,400};
    QRectF overlay(QRectF area,QRect rect) const {
        rect.moveTopLeft(oriented(rect.topLeft()).toPoint());
        const double scale = area.width()/400;
        return {area.left()+rect.x()*scale,area.top()+rect.y()*scale,
                rect.width()*scale,rect.height()*scale};
    }
    QPointF target{200,200};
    std::optional<QPointF> spot;
    std::function<void(QPointF)> clicked;
    Sensor(GalvoController& controller, QWidget* parent) : QWidget(parent)
    {
        spotTimer.setTimerType(Qt::PreciseTimer);
        connect(&spotTimer, &QTimer::timeout, this, [this, &controller] {
            const auto sample = controller.telemetry();
            const bool valid = controller.feedback().mode == ModeProtocol::Track
                && sample.online && sample.fresh(ModeProtocol::Clock::now());
            const auto next = valid ? sample.centroid : std::nullopt;
            if (spot == next) return;

            QRegion dirty;
            if (spot) dirty += dotBounds(*spot).toAlignedRect().adjusted(-1,-1,1,1);
            spot = next;
            if (spot) dirty += dotBounds(*spot).toAlignedRect().adjusted(-1,-1,1,1);
            update(dirty);
        });
    }

    QTimer spotTimer;
    void showEvent(QShowEvent* event) override {
        QWidget::showEvent(event);
        spotTimer.start(5);
    }
    void hideEvent(QHideEvent* event) override {
        spotTimer.stop();
        spot.reset();
        QWidget::hideEvent(event);
    }
    QPointF position(QPointF point) const {
        const auto r = area();
        const auto d = (point+QPointF(.5,.5))*r.width()/viewport().width();
        return r.bottomRight()-oriented(d);
    }
    QRectF dotBounds(QPointF point) const {
        const auto center = position(point).toPoint();
        return QRectF(center-QPoint(4,4),QSizeF(8,8));
    }

    QRectF area() const {
        const int side = qMax(1,qMin(width()-50,height()-42));
        return {(width()-side)/2.+10,(height()-side)/2.-5,double(side),double(side)};
    }
    void mousePressEvent(QMouseEvent* event) override {
        auto r = area();
        if (event->button()!=Qt::LeftButton || !r.contains(event->position())) return;
        const auto pos = event->position();
        const int side = viewport().width();
        auto pixel = [&](double distance) {
            return qBound(0,int(distance*side/r.width()),side-1);
        };
        const QPointF local(pixel(r.right()-pos.x()),pixel(r.bottom()-pos.y()));
        clicked(oriented(local));
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        const auto r = area();
        p.fillRect(r,QColor("#090d10"));
        p.setPen(QColor("#313a40"));
        for (int i=0;i<=4;++i) {
            const double x = r.right()-i*r.width()/4;
            const double y = r.bottom()-i*r.height()/4;
            p.setPen(QColor("#313a40"));
            p.drawLine(QPointF(x,r.top()),QPointF(x,r.bottom()));
            p.drawLine(QPointF(r.left(),y),QPointF(r.right(),y));
            p.setPen(eTheme->getThemeMode()==ElaThemeType::Dark ? QColor("#d3dce6") : QColor("#465d72"));
            const int offset = qMin(viewport().width()-1,viewport().width()*i/4);
            p.drawText(QRectF(x-16,r.bottom()+3,32,19),Qt::AlignCenter,QString::number(offset));
            p.drawText(QRectF(r.left()-34,y-10,30,20),Qt::AlignCenter,QString::number(offset));
        }
        p.drawText(QRectF(r.right()-r.width()/8-9,r.bottom()+3,18,19),Qt::AlignCenter,swapAxes ? "Y" : "X");
        p.drawText(QRectF(r.left()-34,r.top()+r.height()/8-8,30,16),Qt::AlignCenter,swapAxes ? "X" : "Y");
        p.setClipRect(r);
        const auto localTarget = target-targetOrigin();
        if (containsLocal(localTarget)) {
            const auto pos = position(localTarget);
            p.setPen(QPen(gold,2));
            p.drawLine(pos-QPointF(13,0),pos+QPointF(13,0));
            p.drawLine(pos-QPointF(0,13),pos+QPointF(0,13));
        }
        if (spot && containsLocal(*spot)) {
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#ff3030"));
            p.drawEllipse(dotBounds(*spot));
        }
    }
};

class Overview : public QWidget {
public:
    Sensor* sensor;
    explicit Overview(Sensor* source) : sensor(source) { setFixedSize(136,136); }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        QRectF full(3,3,130,130);
        p.fillRect(full,QColor("#10181e"));
        p.setPen(QColor("#41505a"));
        p.drawRect(full);
        p.drawLine(68,3,68,133);
        p.drawLine(3,68,133,68);
        const double scale = full.width()/400;
        if (!sensor->actual.isEmpty()) {
            const auto roi = sensor->overlay(full,sensor->actual);
            p.fillRect(roi,QColor(57,222,214,46));
            p.setPen(QPen(cyan,2));
            p.drawRect(roi);
        }
        if (sensor->draft!=sensor->actual) {
            p.setPen(QPen(Qt::white,1,Qt::DashLine));
            p.drawRect(sensor->overlay(full,sensor->draft));
        }
        p.setPen(QPen(gold,2));
        auto point = full.bottomRight()-(sensor->oriented(sensor->target)+QPointF(.5,.5))*scale;
        p.drawLine(point-QPointF(5,0),point+QPointF(5,0));
        p.drawLine(point-QPointF(0,5),point+QPointF(0,5));
    }
};

class Plot : public QWidget {
public:
    QVector<QPointF> samples;
    using QWidget::QWidget;
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        const QRectF r = rect().adjusted(1,1,-1,-1);
        p.fillRect(r,QColor("#141a1f"));
        p.setPen(QColor("#303b43"));
        for (int i=0;i<=8;++i) {
            p.drawLine(i*width()/8,0,i*width()/8,height());
            p.drawLine(0,i*height()/8,width(),i*height()/8);
        }
        if (samples.isEmpty()) {
            p.setPen(Qt::lightGray);
            p.drawText(rect(),Qt::AlignCenter,"等待数据");
            return;
        }
        double peak = 1;
        for (auto v : samples) peak = qMax(peak,qMax(qAbs(v.x()),qAbs(v.y())));
        for (int axis : {0,1}) {
            QPolygonF line;
            for (int i=0;i<samples.size();++i) {
                double value = axis ? samples[i].y() : samples[i].x();
                line << QPointF(r.right()-(samples.size()-1-i)*r.width()/199,
                                r.center().y()-value*r.height()/(2*peak));
            }
            p.setPen(QPen(axis ? gold : cyan,2));
            p.drawPolyline(line);
        }
    }
};

QFrame* panel()
{
    auto* frame = new QFrame;
    frame->setObjectName("drawingPanel");
    return frame;
}

ElaText* label(QString text,int size=14)
{
    auto* item = new ElaText(text,size,nullptr);
    item->setIsBold(size>14);
    return item;
}
}

TrackingPage::TrackingPage(GalvoController& controller,QWidget* parent) : QWidget(parent)
{
    using namespace ModeProtocol;
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0,0,0,0);
    row->setSpacing(10);
    auto* left = panel();
    row->addWidget(left,1);
    auto* display = new QVBoxLayout(left);
    display->setContentsMargins(14,12,14,12);
    auto* header = new QHBoxLayout;
    auto* fps = label("画面帧率  — FPS");
    auto* windowSize = label("实际开窗  —");
    auto* camera = label("相机  等待数据");
    auto* state = label("跟踪  —");
    for (auto* metric : {fps,windowSize,camera,state}) header->addWidget(metric,1);
    display->addLayout(header);

    auto* view = new QHBoxLayout;
    auto* sensor = new Sensor(controller,this);
    sensor->setMinimumSize(210,200);
    auto* overview = new Overview(sensor);
    view->addWidget(sensor,1);
    auto* side = new QVBoxLayout;
    side->addStretch();
    side->addWidget(label("全幅 · 虚线为预设",14));
    side->addWidget(overview);
    auto* origin = label("左上角  —",13);
    side->addWidget(origin);
    side->addSpacing(10);
    auto* legend = label("<span style='color:#da9811'>✛</span> 期望位置　<span style='color:#ff3030'>●</span> 光斑",13);
    legend->setTextFormat(Qt::RichText);
    side->addWidget(legend);
    auto* swapAxes = new ElaCheckBox("交换 X/Y",this);
    sensor->swapAxes = QSettings().value("tracking/swapAxes",false).toBool();
    swapAxes->setChecked(sensor->swapAxes);
    connect(swapAxes,&QCheckBox::toggled,this,[sensor,overview](bool checked) {
        sensor->swapAxes = checked;
        QSettings().setValue("tracking/swapAxes",checked);
        sensor->update();
        overview->update();
    });
    side->addWidget(swapAxes);
    auto* deviceTarget = label("设备目标  —",13);
    auto* dac = label("DAC  —",13);
    auto* frameNumber = label("相机帧号  —",13);
    for (auto* metric : {deviceTarget,dac,frameNumber}) side->addWidget(metric);
    side->addStretch();
    auto* strip = new QWidget;
    strip->setFixedWidth(182);
    strip->setLayout(side);
    view->addWidget(strip);
    display->addLayout(view,3);

    auto* metrics = new QHBoxLayout;
    auto* xPos = label("实时 X  — px");
    auto* yPos = label("实时 Y  — px");
    auto* energy = label("光斑能量  —");
    auto* validity = label("光斑  等待数据");
    for (auto* metric : {xPos,yPos,energy,validity}) metrics->addWidget(metric,1);
    display->addLayout(metrics);
    auto* errors = label("位置偏差   X  —     Y  —   (px)",15);
    display->addWidget(errors);
    auto* plot = new Plot(this);
    plot->setMinimumHeight(66);
    display->addWidget(plot,1);

    auto* scroll = new ElaScrollArea(this);
    scroll->setFixedWidth(320);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* controls = panel();
    auto* form = new QVBoxLayout(controls);
    form->setContentsMargins(12,12,12,12);
    form->setSpacing(4);
    form->setSizeConstraint(QLayout::SetMinimumSize);
    auto section = [&](QString title) {
        form->addWidget(label(title,16));
        auto* grid = new QGridLayout;
        grid->setVerticalSpacing(3);
        grid->setColumnStretch(1,1);
        grid->setColumnStretch(2,1);
        form->addLayout(grid);
        return grid;
    };
    auto real = [this](QString key,double initial,double low,double high) {
        auto* box = new ParameterBox(this);
        box->setMaximumWidth(QWIDGETSIZE_MAX);
        box->setDecimals(7);
        box->setRange(low,high);
        box->setMinimumWidth(0);
        box->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        if (key.isEmpty()) return box;
        box->setValue(QSettings().value("tracking/"+key,initial).toDouble());
        connect(box,&QDoubleSpinBox::valueChanged,this,[key](double value){
            QSettings().setValue("tracking/"+key,value);
        });
        return box;
    };
    auto integer = [this](QString key,int initial,int maximum) {
        auto* box = new ElaSpinBox(this);
        box->setRange(0,maximum);
        box->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        box->setValue(QSettings().value("tracking/"+key,initial).toInt());
        connect(box,&QSpinBox::valueChanged,this,[key](int value){
            QSettings().setValue("tracking/"+key,value);
        });
        return box;
    };
    auto* targetGrid = section("期望位置");
    auto* x = real({},200,0,51199./128);
    auto* y = real({},200,0,51199./128);
    x->setObjectName("windowTargetX");
    y->setObjectName("windowTargetY");
    targetGrid->addWidget(label("X"),0,0);
    targetGrid->setColumnStretch(2,0);
    targetGrid->setColumnStretch(3,1);
    targetGrid->addWidget(x,0,1);
    targetGrid->addWidget(label("Y"),0,2);
    targetGrid->addWidget(y,0,3);
    auto* apply = new ElaPushButton("设置目标",this);
    form->addWidget(apply);
    // Persist full-frame coordinates so moving the window does not move the saved target.
    auto showTarget = [=](QPointF full) {
        const QSignalBlocker blockX(x), blockY(y);
        const int side = sensor->viewport().width();
        auto local = full-sensor->targetOrigin();
        if (!sensor->containsLocal(local)) local = QPointF(side/2,side/2);
        x->setMaximum(side-1./128);
        y->setMaximum(side-1./128);
        x->setValue(local.x());
        y->setValue(local.y());
        sensor->target = local+sensor->targetOrigin();
        sensor->update();
        overview->update();
    };
    auto restoreTarget = [showTarget] {
        QSettings settings;
        showTarget({settings.value("tracking/targetX",200).toDouble(),
                    settings.value("tracking/targetY",200).toDouble()});
    };
    auto saveTarget = [](QPointF full) {
        QSettings settings;
        settings.setValue("tracking/targetX",full.x());
        settings.setValue("tracking/targetY",full.y());
    };
    auto updateTarget = [=] {
        sensor->target = QPointF(x->value(),y->value())+sensor->targetOrigin();
        saveTarget(sensor->target);
        sensor->update();
        overview->update();
    };
    connect(x,&QDoubleSpinBox::valueChanged,this,updateTarget);
    connect(y,&QDoubleSpinBox::valueChanged,this,updateTarget);
    auto sendTarget = [sensor,saveTarget,&controller] {
        saveTarget(sensor->target);
        controller.submit({target(sensor->target)});
    };
    connect(apply,&QPushButton::clicked,this,sendTarget);
    sensor->clicked = [=,&controller](QPointF point) {
        x->setValue(point.x());
        y->setValue(point.y());
        if (controller.feedback().mode == Track) sendTarget();
    };

    auto* piGrid = section("PI 参数");
    piGrid->addWidget(label("X 轴"),0,1);
    piGrid->addWidget(label("Y 轴"),0,2);
    piGrid->addWidget(label("Kp"),1,0);
    piGrid->addWidget(label("Ki"),2,0);
    auto* limitsGrid = section("DAC 输出范围");
    auto* matrixGrid = section("标定矩阵");
    std::array<ElaDoubleSpinBox*,4> gains, matrix;
    std::array<ElaSpinBox*,4> limits;
    for (int i=0;i<4;++i) {
        gains[i] = real(QString("gain%1").arg(i),0,0,1e12);
        limits[i] = integer(QString("limit%1").arg(i),i%2 ? 65535 : 0,65535);
        matrix[i] = real(QString("matrix%1").arg(i),i==0 || i==3 ? 1 : 0,-1e12,1e12);
        piGrid->addWidget(gains[i],1+i%2,1+i/2);
        limitsGrid->addWidget(limits[i],i/2,1+i%2);
        matrixGrid->addWidget(matrix[i],i/2,1+i%2);
    }
    limitsGrid->addWidget(label("X"),0,0);
    limitsGrid->addWidget(label("Y"),1,0);
    auto* buttons = new QHBoxLayout;
    auto* read = new ElaPushButton("读取参数",this);
    auto* write = new ElaPushButton("写入参数",this);
    buttons->addWidget(read);
    buttons->addWidget(write);
    form->addLayout(buttons);
    connect(read,&QPushButton::clicked,this,[&controller] {
        controller.submit({{Read,QByteArray(1,PI)},{Read,QByteArray(1,Limits)},{Read,QByteArray(1,Matrix)}});
    });
    connect(&controller,&GalvoController::parametersRead,this,[=,&controller](const Parameters& values) {
        for (int i=0;i<4;++i) {
            gains[i]->setValue(values.pi[i]);
            limits[i]->setValue(values.limits[i]);
            matrix[i]->setValue(values.matrix[i]);
        }
        const auto feedback = controller.feedback();
        saveTarget(feedback.target);
        showTarget(feedback.target);
    });
    connect(write,&QPushButton::clicked,this,[=,&controller] {
        Parameters parameters;
        for (int i=0;i<4;++i) {
            parameters.pi[i] = gains[i]->value();
            parameters.matrix[i] = matrix[i]->value();
            parameters.limits[i] = limits[i]->value();
        }
        if (!parameters.valid()) {
            emit controller.statusChanged("请检查 DAC 上下限和矩阵可逆性");
            return;
        }
        auto commands = parameters.writes();
        commands.prepend(target(sensor->target));
        saveTarget(sensor->target);
        controller.submit(commands);
    });

    auto* roi = section("相机开窗");
    auto* size = new ElaComboBox(this);
    for (int n : {400,128,64}) size->addItem(QString("%1 × %1").arg(n),n);
    auto* startX = integer("roiX",0,336);
    auto* startY = integer("roiY",0,336);
    roi->addWidget(label("大小"),0,0);
    roi->addWidget(size,0,1,1,2);
    roi->addWidget(label("左上角"),1,0);
    startX->setSingleStep(4);
    startX->setToolTip("X 按 4 像素向下对齐");
    startX->setPrefix("X ");
    startY->setPrefix("Y ");
    roi->addWidget(startX,1,1);
    roi->addWidget(startY,1,2);
    size->setCurrentIndex(qBound(0,QSettings().value("tracking/window",0).toInt(),2));
    auto updateWindow = [=] {
        const int n = size->currentData().toInt();
        startX->setMaximum(400-n);
        startY->setMaximum(400-n);
        sensor->draft = QRect(startX->value(),startY->value(),n,n);
        if (sensor->preview) restoreTarget();
        QSettings().setValue("tracking/window",size->currentIndex());
        sensor->update();
        overview->update();
    };
    connect(size,&QComboBox::currentIndexChanged,this,updateWindow);
    connect(startX,&QSpinBox::valueChanged,this,updateWindow);
    connect(startY,&QSpinBox::valueChanged,this,updateWindow);
    auto alignX = [startX]{startX->setValue(startX->value()/4*4);};
    connect(startX,&QSpinBox::editingFinished,this,alignX);
    alignX();
    updateWindow();
    auto* center = new ElaPushButton("自动居中",this);
    auto* full = new ElaPushButton("恢复全幅",this);
    auto* send = new ElaPushButton("应用设置",this);
    auto* message = label("",13);
    message->hide();
    auto* actions = new QHBoxLayout;
    actions->addWidget(center);
    actions->addWidget(full);
    form->addLayout(actions);
    form->addWidget(send);
    side->insertWidget(side->count()-1,message);
    connect(center,&QPushButton::clicked,this,[=] {
        const int offset = (400-size->currentData().toInt())/2;
        startX->setValue(offset);
        startY->setValue(offset);
    });
    connect(send,&QPushButton::clicked,this,[=,&controller] {
        alignX();
        controller.applyWindow(sensor->draft);
    });
    connect(full,&QPushButton::clicked,this,[=,&controller] {
        size->setCurrentIndex(0);
        controller.applyWindow(QRect(0,0,400,400));
    });
    connect(&controller,&GalvoController::windowMessage,message,[message](const QString& text) {
        message->setText(text);
        message->setVisible(!text.isEmpty());
    });
    form->addStretch();
    scroll->setWidget(controls);
    auto* right = new QVBoxLayout;
    right->addWidget(scroll,1);
    auto* run = new ElaPushButton("开始跟踪",this);
    run->setFixedHeight(36);
    right->addWidget(run);
    row->addLayout(right);
    connect(run,&QPushButton::clicked,this,[&controller]{
        controller.submit({{Run,QByteArray(1,1)}});
    });
    auto enable = [=,&controller] {
        const bool ready = controller.feedback().mode==Track && !controller.isBusy() && controller.isOpen();
        for (auto* button : {apply,run,read,write}) button->setEnabled(ready);
        for (auto* button : {send,full}) button->setEnabled(ready && !controller.settingWindow());
        for (QWidget* widget : QList<QWidget*>{center,size,startX,startY})
            widget->setEnabled(!controller.settingWindow());
    };
    connect(&controller,&GalvoController::stateChanged,this,enable);
    connect(&controller,&GalvoController::windowMessage,this,enable);
    enable();

    auto* refresh = new QTimer(this);
    refresh->setTimerType(Qt::PreciseTimer);
    connect(refresh,&QTimer::timeout,this,[=,&controller,last=Time{},hadSpot=false]() mutable {
        if (!isVisible()) return;
        const auto now = Clock::now();
        const auto data = controller.feedback();
        const auto sample = controller.telemetry();
        const auto window = controller.windowSnapshot();
        const bool track = data.mode==Track;
        const bool fresh = track && sample.fresh(now);
        const bool stale = controller.expired(now,sample);
        const bool online = fresh && sample.online;
        const bool current = online && now-window.received<=std::chrono::milliseconds(100);
        const auto actual = current ? window.rect : QRect{};
        const bool preview = !track;
        // Keep the last confirmed scale through a brief telemetry gap.
        const auto confirmed = preview ? QRect{} : actual.isEmpty() ? sensor->actual : actual;
        if (confirmed!=sensor->actual || preview!=sensor->preview) {
            sensor->preview = preview;
            sensor->actual = confirmed;
            restoreTarget();
            plot->samples.clear();
            plot->update();
            last = Time{};
        }
        windowSize->setText(actual.isEmpty() ? QString("实际开窗  —") :
                            QString("实际开窗  %1 × %1").arg(actual.width()));
        origin->setText(actual.isEmpty() ? QString("左上角  —") :
                        QString("左上角  (%1, %2)").arg(actual.x()).arg(actual.y()));
        fps->setText(current && window.fps>=0 ? QString("画面帧率  %1 FPS").arg(window.fps) : QString("画面帧率  — FPS"));
        // The camera link flag and the age of the last centroid are independent.
        const bool linkKnown = track && (fresh || now-window.received<=std::chrono::milliseconds(100));
        const bool linked = linkKnown && (data.flags & 0x10);
        camera->setText(linked ? "相机  在线" : linkKnown ? "相机  离线" : "相机  等待数据");
        validity->setText(stale ? "光斑  数据过期" : !online ? "光斑  —" :
                          sample.centroid ? "光斑  有效" : "光斑  无效");
        frameNumber->setText(online ? QString("相机帧号  %1").arg(sample.number) : QString("相机帧号  —"));
        energy->setText(online && sample.dbm ? QString("光斑能量  %1 dBm").arg(*sample.dbm) : QString("光斑能量  —"));
        state->setText("跟踪  "+QStringList{"停止","等待有效光斑","已测到光斑（未闭环）"}.value(track && !stale ? data.state : -1,"—"));
        const auto localTarget = data.target-sensor->targetOrigin();
        QString targetText = "设备目标  —";
        if (track) {
            targetText = sensor->containsLocal(localTarget)
                ? QString("设备目标  %1, %2").arg(localTarget.x()).arg(localTarget.y())
                : QString("设备目标  窗口外");
        }
        deviceTarget->setText(targetText);
        dac->setText(track && (data.flags&1) ? QString("DAC  %1, %2").arg(data.dac.x()).arg(data.dac.y()) : QString("DAC  —"));
        const auto spot = online ? sample.centroid : std::nullopt;
        if (hadSpot==spot.has_value() && last==sample.received) return;
        last = sample.received;
        hadSpot = spot.has_value();
        xPos->setText(spot ? QString("实时 X  %1 px").arg(spot->x(),0,'f',3) : QString("实时 X  — px"));
        yPos->setText(spot ? QString("实时 Y  %1 px").arg(spot->y(),0,'f',3) : QString("实时 Y  — px"));
        if (spot) {
            const auto error = localTarget-*spot;
            plot->samples.append(error);
            if (plot->samples.size()>200) plot->samples.removeFirst();
            errors->setText(QString("位置偏差   X %1    Y %2 px").arg(error.x()).arg(error.y()));
        } else {
            plot->samples.clear();
            errors->setText("位置偏差   X —    Y — px");
        }
        plot->update();
    });
    refresh->start(25);
}
