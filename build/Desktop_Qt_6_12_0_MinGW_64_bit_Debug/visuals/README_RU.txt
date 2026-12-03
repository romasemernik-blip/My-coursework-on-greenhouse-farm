СТРУКТУРА ИЗОБРАЖЕНИЙ GREENHOUSE SIMULATOR

Изображения культур добавляются вручную. Для каждой культуры укажите visual_id в plant_types.txt.
Все три изображения обязательны, иначе культура не появится в списке посадки.

visuals/
  plants/
    tomato/
      tomato_begin.jpg
      tomato_adult.jpg
      tomato_died.jpg
    cucumber/
      cucumber_begin.jpg
      cucumber_adult.jpg
      cucumber_died.jpg
    pepper/
      pepper_begin.jpg
      pepper_adult.jpg
      pepper_died.jpg
  weather/
    clear.jpg
    rain.jpg
    storm.jpg
    snow.jpg

Стадии: begin — молодое растение; adult — взрослое/созревшее; died — погибшее.
Погодные изображения необязательны: если файл отсутствует, интерфейс показывает текстовую подпись.
Формат plant_types.txt поддерживает name_ru (отображаемое название), visual_id, occupied_area (м²),
optimal_light (процент освещённости), temp, hum, water и speed. Старые поля name/temp/hum/water/speed
также поддерживаются для совместимости.
