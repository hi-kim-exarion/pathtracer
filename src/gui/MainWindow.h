#pragma once

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QMainWindow>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>

#include <memory>
#include <vector>

class AudioPlayer;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

private slots:
    void onSimulate();
    void onPlayIR();
    void onSaveWav();

private:
    void setSimulating(bool running);

    // Room
    QDoubleSpinBox* widthSpin_;
    QDoubleSpinBox* heightSpin_;
    QDoubleSpinBox* depthSpin_;
    QComboBox* materialCombo_;

    // Source
    QDoubleSpinBox* srcX_;
    QDoubleSpinBox* srcY_;
    QDoubleSpinBox* srcZ_;

    // Listener
    QDoubleSpinBox* lstX_;
    QDoubleSpinBox* lstY_;
    QDoubleSpinBox* lstZ_;

    // Simulation
    QSpinBox* raysSpin_;
    QSpinBox* sampleRateSpin_;
    QCheckBox* airAbsCheck_;

    // Actions
    QPushButton* simulateBtn_;
    QPushButton* playBtn_;
    QPushButton* saveBtn_;
    QProgressBar* progressBar_;
    QLabel* statusLabel_;
    QLabel* statsLabel_;

    // Result
    std::vector<float> irSamples_;
    uint32_t irSampleRate_ = 0;

    // Audio playback
    std::unique_ptr<AudioPlayer> audioPlayer_;
};
