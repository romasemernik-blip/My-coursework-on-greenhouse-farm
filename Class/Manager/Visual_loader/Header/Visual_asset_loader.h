#pragma once
#include <QString>
#include <QDir>
#include <QFileInfo>

class Plant_visual_loader {
public:
    static bool has_complete_stage_set(const QString& visuals_root, const QString& visual_id) {
        if (visual_id.isEmpty()) return false;
        const QString dir = QDir(visuals_root).filePath("plants/" + visual_id);
        return QFileInfo::exists(QDir(dir).filePath(visual_id + "_begin.jpg")) &&
               QFileInfo::exists(QDir(dir).filePath(visual_id + "_adult.jpg")) &&
               QFileInfo::exists(QDir(dir).filePath(visual_id + "_died.jpg"));
    }
    static QString stage_image(const QString& visuals_root, const QString& visual_id, const QString& suffix) {
        return QDir(QDir(visuals_root).filePath("plants/" + visual_id)).filePath(visual_id + suffix);
    }
};

class Weather_visual_loader {
public:
    static QString image_path(const QString& visuals_root, const QString& weather_key) {
        const QString path = QDir(QDir(visuals_root).filePath("weather")).filePath(weather_key + ".jpg");
        return QFileInfo::exists(path) ? path : QString();
    }
};
