#pragma once
namespace hudtip {
struct Tip {const char *key,*ru,*en;};
inline QString setting(const QString &key){
 static const Tip tips[]={
 {"theme","Готовая палитра и оформление HUD. 20 тем; вручную заданные цвета имеют приоритет.","A ready-made HUD palette and decoration. 20 themes; manual color overrides take priority."},
 {"layout","Расположение показателей в одной компактной плашке: полоса, вертикальная панель, сетка, мини, полный или одна строка. Меняет число строк/столбцов.","Metric arrangement in a compact joined HUD: strip, side, grid, mini, full, or single row. Changes rows/columns."},
 {"separateCards","По умолчанию выключено: единый фон, компактные поля и разделители. Включите для прежних отдельных карточек и их размеров. «Одна строка» остаётся единой, но получает прежние размеры.","Off by default: one background, compact fields and separators. Enable for legacy separate cards/geometry; Single row stays connected with legacy sizing."},
 {"stripHeight","Высота строки в пикселях. Компактная строка по умолчанию 48 px, старый вид 36 px. При малой высоте шрифт автоматически подгоняется; безопасный минимум предотвращает обрезку.","Row height in pixels. Compact default 48 px, legacy 36 px. Constrained rows auto-fit text and keep a safe minimum to avoid clipping."},
 {"density","Ширина отдельных полей строки в процентах от стандартного размера. 100% — исходный размер.","Width of single-row fields as a percentage of the default; 100% = original size."},
 {"stripGap","Расстояние между полями строки в пикселях, только для «Одной строки». Общий зазор тоже учитывается.","Gap between single-row fields in pixels. The general gap also applies."},
 {"stripPad","Внешний отступ строки в пикселях; действует совместно с общими полями.","Outer row padding in pixels, combined with general margins."},
 {"tags","Показывать короткие подписи показателей в одной строке; при «Только значения» скрываются.","Show short names in Single row; Values only hides labels."},
 {"dividers","Разделители внутри общей плашки и между полями строки. Не видны в режиме «Только значения».","Thin separators within joined HUD and between row fields; hidden in Values only mode."},
 {"rowGlass","Только источник эфирной строки. Выберите стекло или вернитесь к обычной теме.","Single-row scene source only. Choose glass or return to classic theme."},
 {"rowGlassBg","Непрозрачность тонированного стекла, 0–100%. Не влияет на текст и мини-графики.","Tinted glass backdrop opacity, 0–100%. Does not affect text or mini graphs."},
 {"rowGlassEdge","Непрозрачность рамки и разделителей, 0–100%. Независима от фона.","Rim and separator opacity, 0–100%, independent of backdrop."},
 {"stripGraphs","Мини-графики внутри строки для показателей с числовой историей. Выключение уменьшает размер работы рендера.","Tiny numeric history graphs inside the row. Disable to reduce rendering work."},
 {"gap","Общий зазор между виджетами в пикселях; действует во всех макетах, включая строку.","General gap between widgets in pixels; all layouts including single row."},
 {"margin","Общие внешние поля HUD в пикселях. Увеличивают свободное пространство по краям.","General outer HUD margins in pixels."},
 {"width","Масштаб ширины полей. В компактном виде ширина подбирается по содержимому; эта настройка уменьшает/увеличивает её. Старый вид использует прежнюю фиксированную ширину.","Field width scale. Compact mode sizes fields from content; this control adjusts their width. Legacy mode keeps fixed card width."},
 {"leading","Дополнительная высота карточек и строки в пикселях. Не меняет размер холста OBS.","Extra card and row height in pixels; does not change the OBS canvas."},
 {"window","Интервал отображаемой истории графика в секундах. Сэмпл примерно раз в секунду, не меняет частоту опроса.","Visible graph history in seconds. Approximately one sample/s; does not change sampling rate."},
 {"audioWindow","Длина отображаемой истории аудио в секундах; действует только на микрофон и звук игры.","Visible audio history in seconds, applies to microphone and desktop sound."},
 {"plain","Оставить только значения: без фона, подписей, графиков и разделителей.","Show values only: hides background, labels, graphs and separators."},
 {"hideRecGroup","Если включено, скрывает все выбранные показатели записи при STOP. По умолчанию они видны, даже без записи.","When enabled, hides selected recording widgets while stopped. Default: show them even when stopped."},
 {"anchor","Привязать этот HUD к одному из четырёх углов холста OBS. Вручную — не менять его положение; заблокированные и групповые элементы не двигаются.","Anchor this HUD to a canvas corner. Manual keeps its position; locked/group children are not repositioned."},
 {"insetX","Горизонтальный отступ от выбранного угла холста OBS, в пикселях; только при привязке к углу.","Horizontal inset from selected OBS canvas corner, in pixels; corner anchoring only."},
 {"insetY","Вертикальный отступ от выбранного угла холста OBS, в пикселях; только при привязке к углу.","Vertical inset from selected OBS canvas corner, in pixels; corner anchoring only."},
 {"scale","Размер самого изображения HUD в процентах. 100% — исходный; 50–300%. Большие размеры могут увеличить нагрузку.","HUD image scale in percent; 100% native, 50–300%. Larger sizes can increase rendering cost."},
 {"hudVisible","Показать или скрыть этот HUD с выбранными эффектами. Не выключает штатный глаз OBS; при скрытии графика нет лишней отрисовки.","Show or hide this HUD with chosen effects. Does not toggle the OBS eye; hidden HUD avoids unnecessary rendering."},
 {"auto","Показывать HUD только во время активной трансляции. В редакторе предпросмотр остаётся доступен.","Show HUD only while streaming. The editor preview remains available."},
 {"scenes","Имена сцен через вертикальную черту |. Только перечисленные сцены разрешают показ HUD; пустое поле — все сцены. Точное совпадение имён.","Scene names separated by |. Only these scenes allow HUD display; empty means all scenes. Exact names."},
 {"privacy","В Dock скрывает полный путь файла и ошибки. В эфирном источнике приватные виджеты запрещены независимо от этой настройки.","Hide full file path and errors in the Dock. Private widgets are always blocked in stream sources."},
 {"ampm","Показывать часы в 12-часовом формате AM/PM вместо 24-часового.","Use 12-hour AM/PM clock instead of 24-hour time."},
 {"microphone","Выберите аудиоисточник OBS для измерения уровня микрофона; пусто — не назначен. Никаких изменений звука.","Choose an OBS audio source to monitor mic level; empty means unassigned. Does not change audio."},
 {"desktop","Выберите аудиоисточник OBS для измерения звука игры/рабочего стола. Пусто — не назначен.","Choose an OBS source for desktop/game sound monitoring; empty is unassigned."},
 {"floor","Порог низкого битрейта трансляции (кбит/с). Ниже порога включается предупреждение; 0 отключает предупреждение о низком потоке.","Low stream bitrate threshold in kb/s. Below it a warning appears; 0 disables low bitrate warning."},
 {"jump","Количество новых потерянных кадров за интервал опроса, после которого появляется предупреждение.","New dropped frames per polling interval that trigger an alert."},
 {"loss","Процент накопленных потерянных/пропущенных кадров, при котором HUD подсвечивает проблему.","Accumulated dropped/skipped frame percentage triggering a warning."},
 {"load","Порог загрузки CPU/GPU в процентах для цветового предупреждения. Не ограничивает загрузку OBS.","CPU/GPU percentage warning threshold; does not limit actual load."},
 {"disk","Порог свободного места диска записи в GiB для предупреждения. Не удаляет файлы и не останавливает запись.","Free recording disk space warning threshold in GiB; does not delete files or stop recording."},
 {"showAnimation","Независимый эффект ПОЯВЛЕНИЯ HUD. 8 вариантов; работает с переключателем HUD, условиями эфира/сцен и в preview, не штатным глазом OBS.","Independent SHOW effect. 8 modes; applies to HUD visibility/conditions and preview, not OBS eye."},
 {"hideAnimation","Независимый эффект СКРЫТИЯ HUD. Воспроизводится от видимого состояния к невидимому; при скрытии прекращается отрисовка.","Independent HIDE effect, from visible to hidden; drawing ceases after completion."},
 {"durationMs","Длительность перехода 100–2000 мс, по умолчанию 550. Для более заметной анимации выберите 800–1500 мс. Разворот начинается с текущего состояния.","Transition duration in ms (100–2000), default 550. Try 800–1500 for a clearer effect. Reversal starts at the current state."},
 {"graphAnimation","Отдельная анимация числовой истории графика: статичный, сдвиг, прорисовка или затухание. Меньше движения и экономия отключают эффекты.","Independent numeric graph history: static, scroll, trace or fade. Reduce motion and performance disable effects."},
 {"activeAnimation","Контрастная анимация верхней границы до 8 px, отдельная лёгкая текстура 15 Гц. Выкл по умолчанию; Меньше движения/Экономия отключают эффект.","High-contrast top-edge animation up to 8 px, independent lightweight 15 Hz texture. Off by default; Reduce motion/Performance disables it."},
 {"bg","Цвет фона карточек; ручной цвет имеет приоритет над темой. Прозрачность — отдельно.","Card background color; overrides theme. Opacity is separate."},
 {"ink","Цвет чисел/значений; предупреждения могут использовать собственный цвет.","Value/number color; warnings may use their own color."},
 {"edge","Цвет декоративной рамки; ручной цвет имеет приоритет над темой.","Decorative border color; overrides theme."},
 {"accent","Цвет графиков, подписей и акцентных элементов; не меняет сами метрики.","Graph, label and accent color; does not modify metrics."},
 {"radius","Радиус скругления рамки в пикселях. Некоторые геометрические темы используют свою форму.","Corner rounding radius in pixels; certain geometric themes use their own shape."},
 {"shadow","Смещение/интенсивность простой тени карточек; 0 выключает её. Без размытия сцены.","Simple card shadow offset/intensity; 0 disables it. No scene blurring."},
 {"ttf","Подключить локальный шрифт TTF/OTF к OBS. Путь не сохраняется при экспорте переносимой копии JSON.","Attach a local TTF/OTF font; its path is omitted from exported portable JSON."},
 {"mono","Использовать системный моноширинный шрифт для значения по умолчанию, чтобы цифры меньше прыгали.","Default monospaced value font keeps digit widths consistent."},
 {"quality","Уровень сглаживания форм/текста/графиков; высокий/максимум используют увеличенный растр. Высокое качество может увеличить CPU.","Shape/text/graph antialiasing level; High/Max supersample and may increase CPU."},
 {"smooth","Сглаживать линии графика, если уровень качества разрешает. Выключение снижает стоимость рисования.","Antialias graph lines when quality permits; disabling reduces drawing work."},
 {"reduce","Отключить движение, оставив статичные данные, без анимаций показа/скрытия, графиков и активности.","Reduce motion: static readings, no show/hide, graph or active animation."},
 {"eco","Режим экономии: более простой растр и отсутствие дополнительных анимаций. События и показания сохраняются.","Economy: simpler raster and no extra animations, readings and alerts still work."},
 {"gray","Сглаживание текста оттенками серого без субпиксельных полос, подходит для прозрачной текстуры.","Grayscale text antialiasing avoids subpixel fringes on transparent textures."},
 {"hint","Намёк растеризатору шрифта: без, вертикальный или полный hinting; результат зависит от системы.","Font rasterizer hinting: none, vertical or full; result depends on platform."},
 {"back","Тёмная подложка за текстом для читаемости в карточках. Не размывает кадр OBS.","Dark text backdrop for card readability; no OBS scene blur."},
 {"outline","Тонкий контур текста в карточках; улучшает читаемость, добавляет проходы рисования.","Thin text outline in cards; improves readability, adds drawing passes."},
 {"textShadow","Простая небольшая тень текста в карточках, без дорогостоящего размытия.","Simple card text shadow without expensive blur."},
 {"glow","Имитированное свечение текста в карточках: 0 — выкл; большее число добавляет проходы рисования.","Simulated card text glow; 0 off, higher values add drawing passes."}
 };
 for(const auto &t:tips)if(key==QString::fromLatin1(t.key))return L(t.ru,t.en);
 if(key.endsWith("Alpha"))return L("Непрозрачность выбранного цвета в процентах. 0 — прозрачно, 100 — полностью непрозрачно.","Opacity of the chosen color, percent: 0 transparent, 100 opaque.");
 if(key.endsWith("Font"))return L("Семейство шрифта для этой роли: значение, подпись, заголовок, график или предупреждение.","Font family for this role: value, label, title, graph or alert.");
 if(key.endsWith("Size"))return L("Размер шрифта этой роли в пикселях. В компактной строке подписи и цифры автоматически подгоняются по высоте и ширине для читаемости.","Font size for this role in pixels. Compact row labels and values auto-fit both height and width for readability.");
 if(key.endsWith("Weight"))return L("Насыщенность шрифта этой роли: 100 — тонкий, 400 — обычный, 700 — жирный, 900 — очень жирный.","Font weight for this role: 100 thin, 400 regular, 700 bold, 900 heavy.");
 if(key.endsWith("Italic"))return L("Наклонный шрифт только для выбранной роли.","Italic style only for this text role.");
 if(key.endsWith("Space"))return L("Межбуквенный интервал для этой роли в пикселях; отрицательный уплотняет текст.","Letter spacing for this role in pixels; negative values tighten text.");
 return L("Настройка текущего HUD. Изменения видны в предпросмотре и сохраняются по OK.","Current HUD setting; preview updates, apply with OK.");
}
inline QString metric(int i){
 static const Tip v[]={
 {"","Статус потока LIVE/OFFLINE/RECONNECTING/ERROR.","Stream status LIVE/OFFLINE/RECONNECTING/ERROR."},
 {"","Длительность эфира, считая с первого наблюдения начала трансляции.","Stream elapsed time since first observed start."},
 {"","Текущий битрейт потока и целевой битрейт энкодера, кбит/с.","Current stream bitrate and video encoder target, kb/s."},
 {"","Минимум, среднее, максимум битрейта с начала наблюдения эфира.","Minimum, average and maximum bitrate since observed stream start."},
 {"","Текущая частота кадров OBS, FPS.","Current OBS frame rate, FPS."},
 {"","Потерянные кадры сети и процент потерь; предупреждения по порогам.","Network dropped frames and percentage; threshold alerts."},
 {"","Пропущенные кадры рендера OBS и их процент.","OBS rendering lagged frames and percentage."},
 {"","Пропущенные кадры кодирования и их процент.","Encoder skipped frames and percentage."},
 {"","Уровень микрофона L/R, пик и RMS; выберите источник в настройках Dock.","Microphone L/R level, peak and RMS; select source in Dock settings."},
 {"","Уровень звука игры/рабочего стола; выберите источник в Dock.","Desktop/game sound level; select source in Dock."},
 {"","Доля CPU процесса OBS, по его встроенным счётчикам.","OBS process CPU use from built-in counters."},
 {"","Общая загрузка CPU всей системы.","Total system CPU utilization."},
 {"","Загрузка 3D-движка GPU процесса OBS; если драйвер поддерживает.","OBS process GPU 3D engine use, if driver exposes it."},
 {"","Загрузка аппаратного видеокодера GPU процесса OBS.","OBS process GPU video encode engine utilization."},
 {"","Выделенная видеопамять процесса OBS в MiB.","OBS process dedicated video memory in MiB."},
 {"","Резидентная оперативная память процесса OBS в MiB.","OBS process resident RAM in MiB."},
 {"","Статус записи REC/PAUSE/STOP, даже вне записи, если не скрыта вся группа.","Recording status REC/PAUSE/STOP, even when stopped unless group hidden."},
 {"","Время активной записи без пауз. При STOP — 00:00:00.","Active recording time excluding pauses. STOP shows 00:00:00."},
 {"","Имя текущего локального файла записи и размер; абсолютный путь в сцене не показывается.","Current local recording basename and size; never full path in scene."},
 {"","Свободное место на диске назначения записи в GiB.","Free space on recording destination disk in GiB."},
 {"","Оценка оставшегося времени записи по скорости расхода места. При неизвестных данных — н/д.","Estimated remaining recording time from storage consumption; N/A if unknown."},
 {"","Время начала/конца эфира. Только Dock.","Stream start/end time. Dock only."},
 {"","Последний путь записи, приватный показатель только в Dock.","Last recording path; private Dock-only widget."},
 {"","Текст ошибок потока/записи; приватный Dock-only виджет.","Stream/recording error text; private Dock-only widget."},
 {"","Сводка завершённого эфира, только Dock.","Completed stream summary, Dock only."},
 {"","Журнал текущих предупреждений и событий, только Dock.","Current alert and event log, Dock only."}
 };
 return i>=0&&i<int(sizeof(v)/sizeof(v[0]))?L(v[i].ru,v[i].en):QString{};
}
inline QString option(const QString &key,int i){
 if(key=="showAnimation"||key=="hideAnimation"){
  static const Tip v[]={
   {"","Мгновенный показ/скрытие, без движения.","Instant show/hide, no movement."},
   {"","Плавно меняется прозрачность всей плашки.","Smooth opacity transition."},
   {"","Заметный сдвиг до 65% ширины HUD в сторону края с прозрачностью.","Visible slide up to 65% of HUD width toward the edge with fade."},
   {"","Заметный вертикальный сдвиг до 80% высоты, возвращается на место с прозрачностью.","Visible vertical slide up to 80% of HUD height with fade."},
   {"","Плашка плавно вырастает от 50% до полного размера.","HUD scales smoothly from 50% to full size."},
   {"","Боковая шторка раскрывает плашку от края к краю, без размытия.","Side wipe reveals the HUD across its width, no blur."},
   {"","Плашка раскрывается из центра одновременно по ширине и высоте.","Centered reveal expands in both width and height."},
   {"","Вертикальное раскрытие от края по высоте. Пиксели за границей скрыты намеренно.","Vertical unfolding from the edge; clipping is intentional."}
  };
  if(i>=0&&i<int(sizeof(v)/sizeof(v[0])))return L(v[i].ru,v[i].en);
 }
 if(key=="graphAnimation"){
  static const Tip v[]={{"","График обновляется по новым данным без анимации.","New data without graph animation."},{"","История плавно смещается на один отсчёт.","History scrolls by one sample smoothly."},{"","Яркая линия прорисовывается по истории.","A bright trace travels across history."},{"","Прозрачность линии и акцент последней точки меняются плавно.","Line opacity and latest-point accent change smoothly."}};
  if(i>=0&&i<4)return L(v[i].ru,v[i].en);
 }
 if(key=="activeAnimation"){
  static const Tip v[]={{"","Дополнительная анимация выключена: самая низкая нагрузка.","Extra animation disabled: lowest overhead."},{"","Мягко меняется яркость верхней границы без размытия.","Top border brightness pulses without blur."},{"","Небольшая точка акцента плавно пульсирует.","Small accent dot pulses gently."},{"","Тонкий блик перемещается по верхней границе.","Thin highlight travels along the top edge."},{"","Небольшие сегменты индикатора активности сменяются по очереди.","Small activity indicator segments cycle."}};
  if(i>=0&&i<5)return L(v[i].ru,v[i].en);
 }
 if(key=="theme"){
  static const Tip v[]={
   {"","Тёмно-синяя базовая палитра.","Dark navy default palette."},{"","Мятные акценты.","Mint accents."},{"","Контрастный терминальный зелёный.","High-contrast terminal green."},{"","Фиолетовая палитра.","Purple palette."},{"","Ледяные голубые акценты.","Icy blue accents."},{"","Светлая тема с тёмным текстом.","Light theme with dark text."},{"","Коралловые акценты.","Coral accents."},{"","Яркий электрический акцент.","Bright electric accent."},{"","Розовая палитра.","Rose accents."},{"","Монохромная палитра.","Monochrome palette."},{"","Неоновый закат с цветным градиентом.","Neon sunset with colored gradient."},{"","Тёплый градиент с контрастным акцентом.","Warm gradient with contrast accent."},{"","Цветные декоративные блоки.","Colorful decorative blocks."},{"","Угловатый индустриальный HUD.","Angular industrial HUD."},{"","Зимние декоративные огни.","Decorative winter lights."},{"","Изумрудный терминал: тёмно-зелёная геометрия и акценты.","Emerald terminal: deep green geometry and accents."},{"","Янтарный индустриальный: тёплые золотые метки.","Amber industrial: warm golden markers."},{"","Арктический голубой: прохладная синяя палитра.","Arctic blue: cool blue palette."},{"","Графит: тёмная монохромная структура.","Graphite mono: dark monochrome structure."},{"","Мягкий фиолетовый: спокойные сиреневые акценты.","Soft violet: calm lilac accents."}
  };
  if(i>=0&&i<int(sizeof(v)/sizeof(v[0])))return L(v[i].ru,v[i].en);
 }
 return setting(key);
}
}
