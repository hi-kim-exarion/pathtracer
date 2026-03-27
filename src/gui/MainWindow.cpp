#include "MainWindow.h"
#include "AudioPlayer.h"

#include "ir_generator.h"
#include "room.h"
#include "tracer.h"

#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QtConcurrent>

// ── Helper: create a QDoubleSpinBox with range and default ───────────────────
static QDoubleSpinBox* makeDoubleSpin(double min, double max, double val,
                                      double step = 0.1, int decimals = 1) {
    auto* s = new QDoubleSpinBox;
    s->setRange(min, max);
    s->setValue(val);
    s->setSingleStep(step);
    s->setDecimals(decimals);
    return s;
}

// ── Constructor ──────────────────────────────────────────────────────────────
MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent), audioPlayer_(std::make_unique<AudioPlayer>()) {
    setWindowTitle("Path Tracer RIR Simulator");
    setMinimumSize(520, 580);

    auto* central = new QWidget;
    setCentralWidget(central);

    auto* mainLayout = new QHBoxLayout(central);

    // ── Left column: parameters ──────────────────────────────────────────────
    auto* leftLayout = new QVBoxLayout;

    // Room group
    auto* roomGroup = new QGroupBox("Room");
    auto* roomForm = new QFormLayout(roomGroup);
    widthSpin_  = makeDoubleSpin(0.5, 100.0, 10.0);
    heightSpin_ = makeDoubleSpin(0.5, 50.0, 3.0);
    depthSpin_  = makeDoubleSpin(0.5, 100.0, 8.0);
    materialCombo_ = new QComboBox;
    materialCombo_->addItems({"concrete", "brick", "wood", "glass",
                              "carpet", "curtain", "plaster", "acoustic_tile"});
    roomForm->addRow("Width (m)", widthSpin_);
    roomForm->addRow("Height (m)", heightSpin_);
    roomForm->addRow("Depth (m)", depthSpin_);
    roomForm->addRow("Material", materialCombo_);
    leftLayout->addWidget(roomGroup);

    // Source group
    auto* srcGroup = new QGroupBox("Source");
    auto* srcForm = new QFormLayout(srcGroup);
    srcX_ = makeDoubleSpin(-100, 100, 2.0);
    srcY_ = makeDoubleSpin(-100, 100, 1.5);
    srcZ_ = makeDoubleSpin(-100, 100, 2.0);
    srcForm->addRow("X", srcX_);
    srcForm->addRow("Y", srcY_);
    srcForm->addRow("Z", srcZ_);
    leftLayout->addWidget(srcGroup);

    // Listener group
    auto* lstGroup = new QGroupBox("Listener");
    auto* lstForm = new QFormLayout(lstGroup);
    lstX_ = makeDoubleSpin(-100, 100, 7.0);
    lstY_ = makeDoubleSpin(-100, 100, 1.5);
    lstZ_ = makeDoubleSpin(-100, 100, 5.0);
    lstForm->addRow("X", lstX_);
    lstForm->addRow("Y", lstY_);
    lstForm->addRow("Z", lstZ_);
    leftLayout->addWidget(lstGroup);

    // Simulation group
    auto* simGroup = new QGroupBox("Simulation");
    auto* simForm = new QFormLayout(simGroup);
    raysSpin_ = new QSpinBox;
    raysSpin_->setRange(1000, 10000000);
    raysSpin_->setValue(100000);
    raysSpin_->setSingleStep(10000);
    sampleRateSpin_ = new QSpinBox;
    sampleRateSpin_->setRange(8000, 192000);
    sampleRateSpin_->setValue(48000);
    sampleRateSpin_->setSingleStep(1000);
    airAbsCheck_ = new QCheckBox("Enabled");
    airAbsCheck_->setChecked(true);
    simForm->addRow("Rays", raysSpin_);
    simForm->addRow("Sample Rate", sampleRateSpin_);
    simForm->addRow("Air Absorption", airAbsCheck_);
    leftLayout->addWidget(simGroup);

    leftLayout->addStretch();

    // ── Right column: output + actions ───────────────────────────────────────
    auto* rightLayout = new QVBoxLayout;

    // Output group
    auto* outGroup = new QGroupBox("Output");
    auto* outLayout = new QVBoxLayout(outGroup);
    statusLabel_ = new QLabel("Status: Ready");
    statsLabel_ = new QLabel("");
    progressBar_ = new QProgressBar;
    progressBar_->setRange(0, 100);
    progressBar_->setValue(0);
    outLayout->addWidget(statusLabel_);
    outLayout->addWidget(progressBar_);
    outLayout->addWidget(statsLabel_);
    rightLayout->addWidget(outGroup);

    // Buttons
    auto* btnLayout = new QVBoxLayout;
    simulateBtn_ = new QPushButton("Simulate");
    playBtn_ = new QPushButton("Play IR");
    saveBtn_ = new QPushButton("Save WAV...");
    playBtn_->setEnabled(false);
    saveBtn_->setEnabled(false);
    simulateBtn_->setMinimumHeight(40);
    playBtn_->setMinimumHeight(40);
    saveBtn_->setMinimumHeight(40);
    btnLayout->addWidget(simulateBtn_);
    btnLayout->addWidget(playBtn_);
    btnLayout->addWidget(saveBtn_);
    rightLayout->addLayout(btnLayout);

    rightLayout->addStretch();

    // ── Assemble ─────────────────────────────────────────────────────────────
    mainLayout->addLayout(leftLayout, 1);
    mainLayout->addLayout(rightLayout, 1);

    // ── Connections ──────────────────────────────────────────────────────────
    connect(simulateBtn_, &QPushButton::clicked, this, &MainWindow::onSimulate);
    connect(playBtn_, &QPushButton::clicked, this, &MainWindow::onPlayIR);
    connect(saveBtn_, &QPushButton::clicked, this, &MainWindow::onSaveWav);
}

MainWindow::~MainWindow() = default;

// ── Simulate ─────────────────────────────────────────────────────────────────
void MainWindow::onSimulate() {
    setSimulating(true);

    // Read parameters from UI
    float w = widthSpin_->value();
    float h = heightSpin_->value();
    float d = depthSpin_->value();
    std::string mat = materialCombo_->currentText().toStdString();

    TracerConfig cfg;
    cfg.sourcePos = {srcX_->value(), srcY_->value(), srcZ_->value()};
    cfg.listenerPos = {lstX_->value(), lstY_->value(), lstZ_->value()};
    cfg.numRays = raysSpin_->value();
    cfg.airAbsorption = airAbsCheck_->isChecked();

    uint32_t sr = sampleRateSpin_->value();

    // Run in background thread
    auto* future = new QFutureWatcher<std::vector<float>>(this);

    connect(future, &QFutureWatcher<std::vector<float>>::finished, this,
            [this, future, sr]() {
                irSamples_ = future->result();
                irSampleRate_ = sr;

                if (irSamples_.empty()) {
                    statusLabel_->setText("Status: No paths found");
                    statsLabel_->setText("");
                } else {
                    float durMs = static_cast<float>(irSamples_.size()) / sr * 1000.0f;
                    statusLabel_->setText("Status: Done");
                    statsLabel_->setText(
                        QString("IR: %1 samples (%2 ms)")
                            .arg(irSamples_.size())
                            .arg(durMs, 0, 'f', 1));
                    playBtn_->setEnabled(true);
                    saveBtn_->setEnabled(true);
                }
                setSimulating(false);
                future->deleteLater();
            });

    future->setFuture(QtConcurrent::run([this, w, h, d, mat, cfg, sr]() {
        ShoeboxRoom room(w, h, d);
        room.SetAllWallsMaterial(mat);

        auto paths = TraceRays(room, cfg, [this](int cur, int total) {
            int pct = total > 0 ? cur * 100 / total : 0;
            QMetaObject::invokeMethod(progressBar_, "setValue",
                                      Qt::QueuedConnection, Q_ARG(int, pct));
            QMetaObject::invokeMethod(statusLabel_, "setText",
                                      Qt::QueuedConnection,
                                      Q_ARG(QString, QString("Tracing: %1%").arg(pct)));
        });

        QMetaObject::invokeMethod(statusLabel_, "setText",
                                  Qt::QueuedConnection,
                                  Q_ARG(QString, QString("Generating IR...")));

        return GenerateFilteredIR(paths, sr);
    }));
}

// ── Play IR ──────────────────────────────────────────────────────────────────
void MainWindow::onPlayIR() {
    if (irSamples_.empty() || irSampleRate_ == 0) return;

    if (audioPlayer_->IsPlaying()) {
        audioPlayer_->Stop();
        playBtn_->setText("Play IR");
        statusLabel_->setText("Status: Stopped");
    } else {
        audioPlayer_->Play(irSamples_, irSampleRate_);
        playBtn_->setText("Stop");
        statusLabel_->setText("Status: Playing IR...");
    }
}

// ── Save WAV ─────────────────────────────────────────────────────────────────
void MainWindow::onSaveWav() {
    if (irSamples_.empty()) return;

    QString path = QFileDialog::getSaveFileName(
        this, "Save RIR", "rir.wav", "WAV Files (*.wav)");
    if (path.isEmpty()) return;

    if (WriteWav(path.toStdString(), irSamples_, irSampleRate_)) {
        statusLabel_->setText("Saved: " + path);
    } else {
        QMessageBox::warning(this, "Error", "Failed to write WAV file.");
    }
}

// ── UI state helper ──────────────────────────────────────────────────────────
void MainWindow::setSimulating(bool running) {
    simulateBtn_->setEnabled(!running);
    playBtn_->setEnabled(!running && !irSamples_.empty());
    saveBtn_->setEnabled(!running && !irSamples_.empty());
    if (running) {
        progressBar_->setValue(0);
        statsLabel_->setText("");
    }
}
