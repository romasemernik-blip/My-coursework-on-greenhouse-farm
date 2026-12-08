#include "Class/Manager/Persistence/Header/Auto_save_manager.h"
Auto_save_manager::Auto_save_manager(QObject* parent) : QObject(parent) {
    timer_.setParent(this);
    QObject::connect(&timer_, &QTimer::timeout, this, [this]() { save_now(); });
}
void Auto_save_manager::start(int interval_ms, std::function<void()> callback) {
    save_callback_ = std::move(callback);
    timer_.start(interval_ms);
}
void Auto_save_manager::stop() { timer_.stop(); }
void Auto_save_manager::save_now() const { if (save_callback_) save_callback_(); }
