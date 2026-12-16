cmake_minimum_required(VERSION 3.16)
project(GreenhouseSimulator LANGUAGES CXX)

# Runtime data is stored in the project directory (project_data/ and logs/).
add_compile_definitions(GREENHOUSE_PROJECT_DIR="${CMAKE_SOURCE_DIR}")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# =========================================================================
# УМНЫЙ ПОИСК QT
# =========================================================================
# 1. Ищем стандартный путь установки Qt (C:/Qt/6.x.x/mingw_64 или C:/Qt/5.15.2/mingw81_64)
# Если вы ставили Qt по умолчанию, CMake сам найдет его здесь.
file(GLOB QT_INSTALL_DIRS "C:/Qt/*/mingw*_64" "C:/Qt/*/msvc*_64")
if(QT_INSTALL_DIRS)
    list(GET QT_INSTALL_DIRS 0 QT_DEFAULT_PATH)
    list(APPEND CMAKE_PREFIX_PATH ${QT_DEFAULT_PATH})
    message(STATUS "Found potential Qt installation at: ${QT_DEFAULT_PATH}")
endif()

# 2. Пытаемся подключить Qt6, если не получается — Qt5
find_package(Qt6 COMPONENTS Widgets QUIET)
if(NOT Qt6_FOUND)
    message(STATUS "Qt6 not found, trying Qt5...")
    find_package(Qt5 5.12 COMPONENTS Widgets REQUIRED)
    
    # Для Qt5 линкуем Qt5::Widgets
    set(QT_LIBRARIES Qt5::Widgets)
else()
    message(STATUS "Qt6 found successfully.")
    # Для Qt6 линкуем Qt6::Widgets
    set(QT_LIBRARIES Qt6::Widgets)
endif()
# =========================================================================

# Список всех ваших .cpp файлов
set(SOURCES
    main.cpp
    
    # Base
    Class/Base/Cpp/Bed.cpp
    Class/Base/Cpp/Bed_inventory.cpp
    Class/Base/Cpp/Bed_environment.cpp
    Class/Base/Cpp/Plant_traits.cpp
    Class/Base/Cpp/Plant_identity.cpp
    Class/Base/Cpp/Equipment.cpp
    Class/Base/Cpp/Greenhouse.cpp
    Class/Base/Cpp/Greenhouse_properties.cpp
    Class/Base/Cpp/Human.cpp
    Class/Base/Cpp/Operation.cpp
    Class/Base/Cpp/Plant.cpp
    Class/Base/Cpp/Plant_environment.cpp
    Class/Base/Cpp/Schedule.cpp
    Class/Base/Cpp/Storage.cpp
    Class/Manager/Authorization/Cpp/Authorization_manager.cpp
    Class/Manager/Authorization/Cpp/Pbkdf2_password_hasher.cpp
    Class/Manager/Persistence/Cpp/Auto_save_manager.cpp
    Class/Manager/Planting/Cpp/Planting_service.cpp
    Class/Manager/Equipment_service/Cpp/Equipment_repair_service.cpp
    Class/Manager/Bed_care/Cpp/Bed_care_service.cpp
    Class/Manager/Bed_management/Cpp/Bed_management_service.cpp
    Class/Manager/Simulation/Cpp/Simulation_service.cpp
    Class/Manager/Factory/Cpp/Equipment_factory.cpp
    Class/Manager/Factory/Cpp/Human_factory.cpp
    Class/Greenhouse/Cpp/Greenhouse_manager.cpp
    
    # Inheritor / Equipment
    Class/Inheritor/Equipment/Cpp/Permanent_Equipment.cpp
    Class/Inheritor/Equipment/Cpp/Single_use_Equipment.cpp
    
    # Inheritor / Human
    Class/Inheritor/Human/Cpp/Agronomist.cpp
    Class/Inheritor/Human/Cpp/Operator.cpp
    
    # Inheritor / Inheritor2 / Equipment
    Class/Inheritor/Inheritor2/Permanent_Equipment/Cpp/Lighting.cpp
    Class/Inheritor/Inheritor2/Permanent_Equipment/Cpp/Air_conditioner.cpp
    Class/Inheritor/Inheritor2/Permanent_Equipment/Cpp/CO2_regulator.cpp
    Class/Inheritor/Inheritor2/Permanent_Equipment/Cpp/CO2_generator.cpp
    Class/Inheritor/Inheritor2/Permanent_Equipment/Cpp/Solar_panel.cpp
    Class/Inheritor/Inheritor2/Permanent_Equipment/Cpp/Soil_conditioner_equipment.cpp
    Class/Inheritor/Inheritor2/Permanent_Equipment/Cpp/Ventilation_Equipment.cpp
    Class/Inheritor/Inheritor2/Permanent_Equipment/Cpp/Light_sensor.cpp
    Class/Inheritor/Inheritor2/Permanent_Equipment/Cpp/CO2_sensor.cpp
    Class/Inheritor/Inheritor2/Permanent_Equipment/Cpp/Humidity_sensor.cpp
    Class/Inheritor/Inheritor2/Permanent_Equipment/Cpp/Sensor.cpp
    Class/Inheritor/Inheritor2/Single_use_Equipment/Cpp/Fertilizer_Equipment.cpp
    Class/Inheritor/Inheritor2/Single_use_Equipment/Cpp/Watering_Equipment.cpp
    
    # Inheritor / Operation
    Class/Inheritor/Operation/Cpp/Auto_Operation.cpp
    Class/Inheritor/Operation/Cpp/Collect.cpp
    Class/Inheritor/Operation/Cpp/Planting_crop.cpp
    
    # Manager / File_manager
    Class/Manager/File_manager/Cpp/File_manager.cpp
    Class/Manager/File_manager/Cpp/Human_loader.cpp
    Class/Manager/File_manager/Cpp/Plant_type_data.cpp
    Class/Manager/File_manager/Cpp/Plant_type_loader.cpp
    Class/Manager/File_manager/Cpp/Progress_saver.cpp
    Class/Manager/File_manager/Cpp/Storage_loader.cpp
    Class/Manager/File_manager/Cpp/Equipment_loader.cpp
    Class/Manager/File_manager/Cpp/Bed_loader.cpp
    
    # Manager / Input_manager
    Class/Manager/Input_manager/Cpp/Input_reader.cpp
    
    # Manager / Time_manager
    Class/Manager/Time_manager/Cpp/Time_manager.cpp
    
    # UI
    Class/UI/Cpp/MainWindow_startup.cpp
    Class/UI/Cpp/MainWindow_runtime_actions.cpp
    Class/UI/Controller/Cpp/StartupController.cpp
    Class/UI/Controller/Cpp/StaffController.cpp
    Class/UI/Controller/Cpp/EquipmentController.cpp
    Class/UI/Controller/Cpp/PlantController.cpp
    Class/UI/Controller/Cpp/PersistenceController.cpp
    Class/UI/Cpp/MainWindow_ui.cpp
    Class/UI/Cpp/MainWindow_schedule_actions.cpp
    Class/UI/Cpp/MainWindow_data.cpp
    Class/UI/Cpp/MainWindow_views.cpp
    Class/UI/Cpp/MainWindow_persistence.cpp
    Class/UI/Cpp/EnvironmentIndicatorsWidget.cpp
)

# Файлы заголовков
set(HEADERS
    Class/UI/Controller/Header/StartupController.h
    Class/UI/Controller/Header/StaffController.h
    Class/UI/Controller/Header/EquipmentController.h
    Class/UI/Controller/Header/PlantController.h
    Class/UI/Controller/Header/PersistenceController.h
    Class/UI/Header/MainWindow.h
    Class/UI/Header/MainWindow_state.h
    Class/UI/Header/MainWindow_runtime_support.h
    Class/Base/Header/Plant_environment.h
    Class/Base/Header/Bed_environment.h
    Class/Base/Header/Greenhouse_properties.h
    Class/UI/Header/EnvironmentIndicatorsWidget.h
    Class/Manager/Authorization/Header/Pbkdf2_password_hasher.h
)

add_executable(GreenhouseSimulator ${SOURCES} ${HEADERS}
    Class/Logger/Cpp/System_logger.cpp
    Class/Logger/Cpp/Action_logger.cpp
    Class/Base/Cpp/Weather.cpp
    Class/Inheritor/Weather/Header/Storm.h
    Class/UI/Header/BedsWidget.h
    Class/Exception/Header/All_exception.h
    Class/UI/Cpp/BedsWidget.cpp
    Class/UI/Header/BottomPanelWidget.h
    Class/UI/Cpp/BottomPanelWidget.cpp)

target_include_directories(GreenhouseSimulator PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(GreenhouseSimulator PRIVATE ${QT_LIBRARIES})

# Шаблон теплицы, отдельный каталог растений и служебные данные поставляются рядом с приложением.
# Дополнительные ресурсы копируются только если они присутствуют в исходном проекте.
# Это позволяет собирать приложение даже при передаче исходников без внешних ресурсов.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/project_data")
    add_custom_command(TARGET GreenhouseSimulator POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/project_data"
            "$<TARGET_FILE_DIR:GreenhouseSimulator>/project_data")
else()
    message(STATUS "project_data directory not found; runtime data will need to be supplied separately.")
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/visuals")
    add_custom_command(TARGET GreenhouseSimulator POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/visuals"
            "$<TARGET_FILE_DIR:GreenhouseSimulator>/visuals")
else()
    message(STATUS "visuals directory not found; visual assets will need to be supplied separately.")
endif()
