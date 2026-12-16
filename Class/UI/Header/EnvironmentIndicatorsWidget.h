#pragma once
#include <QWidget>
#include <QLabel>
#include <array>
class EnvironmentIndicatorsWidget : public QWidget {
    Q_OBJECT
public:
    explicit EnvironmentIndicatorsWidget(QWidget* parent = nullptr);
    void set_values(double light, double humidity, double ph, double co2, double temperature = 20.0);
private:
    std::array<QLabel*,5> values_{};
};
