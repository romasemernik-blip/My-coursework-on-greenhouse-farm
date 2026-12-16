#pragma once
#include "Class/Exception/Header/Greenhouse_exception.h"
#include <string>
#include <string_view>

class File_open_exception : public Greenhouse_exception {
private:
    std::string path_;
    std::string mode_;
public:
    File_open_exception(const std::string& path, const std::string& mode)
        : Greenhouse_exception(make_message(path, mode))
        , path_(path)
        , mode_(mode)
    {}

    const std::string& path() const noexcept { return path_; }
    const std::string& mode() const noexcept { return mode_; }

private:
    static std::string make_message(std::string_view path, std::string_view mode) {
        std::string action;
        if (mode == "writing") action = "записи";
        else if (mode == "reading") action = "чтения";
        else if (mode == "flushing") action = "завершения записи";
        else if (mode == "closing") action = "закрытия";
        else if (mode == "committing") action = "сохранения";
        else if (mode == "writing greenhouse registry") action = "записи реестра теплиц";
        else if (mode == "updating greenhouse registry") action = "обновления реестра теплиц";
        else if (mode == "authorization file is missing, empty, or unreadable")
            action = "файл авторизации отсутствует, пуст или недоступен для чтения";
        else if (mode == "greenhouse registry failed integrity validation")
            action = "проверка целостности реестра теплиц не пройдена";
        else if (mode == "current greenhouse is missing from registry or is not the active entry")
            action = "текущая теплица отсутствует в реестре или не отмечена как активная";
        else if (mode == "save directory is missing or not writable")
            action = "папка сохранения отсутствует или недоступна для записи";
        else action = std::string(mode);

        return "Не удалось выполнить операцию с файлом «" + std::string(path) + "»: " + action + ".";
    }
};