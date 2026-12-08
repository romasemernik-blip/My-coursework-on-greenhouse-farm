#pragma once
#include <QObject>
#include <QTimer>
#include <functional>

class Auto_save_manager : public QObject {
public:
    explicit Auto_save_manager(QObject* parent = nullptr);
    void start(int interval_ms, std::function<void()> save_callback);
    void stop();
    void save_now() const;
private:
    QTimer timer_;
    std::function<void()> save_callback_;
};
