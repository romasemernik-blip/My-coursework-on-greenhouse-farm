#include "Class/UI/Header/Qt_owned_factory.h"
#include "Class/UI/Header/BottomPanelWidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSignalBlocker>
#include <QScrollBar>
#include <cmath>

BottomPanelWidget::BottomPanelWidget(QWidget *parent) : QWidget(parent) {
    auto* layout = make_parent_owned<QVBoxLayout>(this);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(4);
    auto* time_layout = make_parent_owned<QHBoxLayout>();
    time_layout->setSpacing(5); 

    weather_label_ = make_parent_owned<QLabel>("Погода: Ясно", this);
    weather_label_->setStyleSheet("color: #e67e22; font-weight: bold;");
    
    time_label_ = make_parent_owned<QLabel>("Время: День 1 | 00:00", this);
    time_label_->setStyleSheet("font-weight: bold;");
    
    speed_label_ = make_parent_owned<QLabel>("Скорость: x1", this);
    
    speed_combo_ = make_parent_owned<QComboBox>(this);
    speed_combo_->addItem("x0.1", 0.1);
    speed_combo_->addItem("x0.25", 0.25);
    speed_combo_->addItem("x0.5", 0.5);
    speed_combo_->addItem("x1", 1.0);
    speed_combo_->addItem("x2", 2.0);
    speed_combo_->addItem("x5", 5.0);
    speed_combo_->addItem("x10", 10.0);
    speed_combo_->addItem("x20", 20.0);
    speed_combo_->addItem("x50", 50.0);
    speed_combo_->addItem("x100", 100.0);
    speed_combo_->addItem("x250", 250.0);
    speed_combo_->addItem("x500", 500.0);
    speed_combo_->addItem("x1000", 1000.0);
    speed_combo_->addItem("x2500", 2500.0);
    speed_combo_->setCurrentIndex(3);
    speed_combo_->setEnabled(false);
    connect(speed_combo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &BottomPanelWidget::speed_changed);

    time_layout->addWidget(weather_label_);
    time_layout->addWidget(time_label_);
    time_layout->addWidget(speed_label_);
    time_layout->addWidget(speed_combo_);
    time_layout->addStretch();
    layout->addLayout(time_layout);

    log_widget_ = make_parent_owned<QTextEdit>(this);
    log_widget_->setReadOnly(true);
    log_widget_->setMinimumHeight(65);
    log_widget_->setMaximumHeight(105);
    log_widget_->setPlaceholderText("Здесь отображаются события теплицы и действия персонала");
    layout->addWidget(log_widget_);
}

void BottomPanelWidget::set_time_text(const QString& text) { time_label_->setText(text); }
void BottomPanelWidget::set_weather_text(const QString& text) { weather_label_->setText(text); }
void BottomPanelWidget::set_speed_text(const QString& text) { speed_label_->setText(text); }
void BottomPanelWidget::set_speed_multiplier(double multiplier) {
    int best_index = 3; // x1 — безопасное значение по умолчанию
    for (int i = 0; i < speed_combo_->count(); ++i) {
        const double candidate = speed_combo_->itemData(i).toDouble();
        if (std::abs(candidate - multiplier) < 1e-9) {
            best_index = i;
            break;
        }
    }
    {
        const QSignalBlocker blocker(speed_combo_);
        speed_combo_->setCurrentIndex(best_index);
    }
    set_speed_text(QString("Скорость: x%1").arg(speed_combo_->itemData(best_index).toDouble(), 0, 'g', 3));
}
void BottomPanelWidget::set_speed_control_enabled(bool enabled) { speed_combo_->setEnabled(enabled); speed_combo_->setToolTip(enabled ? "Скорость симуляции доступна администратору" : "Изменять скорость симуляции может только администратор"); }
void BottomPanelWidget::log_message(const QString& msg) {
    if (!log_widget_) return;
    auto* bar = log_widget_->verticalScrollBar();
    const int previous_scroll = bar ? bar->value() : 0;
    log_widget_->append(msg);
    // Новые сообщения больше не прокручивают журнал автоматически.
    if (bar) bar->setValue(previous_scroll);
}