#include "Class/UI/Header/Qt_owned_factory.h"
#include "Class/UI/Header/EnvironmentIndicatorsWidget.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QStringList>
EnvironmentIndicatorsWidget::EnvironmentIndicatorsWidget(QWidget* parent) : QWidget(parent) {
    auto* row = make_parent_owned<QHBoxLayout>(this); row->setContentsMargins(8,4,8,4); row->setSpacing(10);
    const QStringList icons = {"☀ Освещённость", "💧 Влажность", "⚗ pH почвы", "◉ CO₂", "🌡 Температура"};
    for (int i=0;i<5;++i) {
        auto* card = make_parent_owned<QWidget>(this); auto* col = make_parent_owned<QVBoxLayout>(card); col->setContentsMargins(8,4,8,4); col->setSpacing(2);
        auto* title = make_parent_owned<QLabel>(icons[i], card); title->setStyleSheet("font-weight:600; color:#315d3b;");
        values_[i] = make_parent_owned<QLabel>("—", card); values_[i]->setStyleSheet("font-size:15px; font-weight:700; color:#203b29;");
        col->addWidget(title); col->addWidget(values_[i]); card->setStyleSheet("QWidget{background:#edf5ed;border:1px solid #cbdccb;border-radius:7px;}"); row->addWidget(card,1);
    }
}
void EnvironmentIndicatorsWidget::set_values(double light,double humidity,double ph,double co2,double temperature) {
    values_[0]->setText(QString::number(light,'f',1)+"%"); values_[1]->setText(QString::number(humidity,'f',1)+"%");
    values_[2]->setText(QString::number(ph,'f',2)); values_[3]->setText(QString::number(co2,'f',0)+" ppm"); values_[4]->setText(QString::number(temperature,'f',1)+" °C");
}
