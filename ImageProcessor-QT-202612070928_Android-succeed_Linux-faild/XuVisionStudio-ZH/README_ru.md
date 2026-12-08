# XuVision Studio

> Профессиональный обработчик изображений одним файлом · Руководство по использованию, сборке и выпуску  
> Версия 1.0.0 · Автор: Сюй Моу (подпись только в окне «О программе» и комментариях кода)

![Главное окно](docs/assets/main.png)

*Главное окно*

## 1. Обзор

XuVision Studio — настольный обработчик изображений для фотографов: импорт → проявка RAW → имитация плёнки → базовые и
локальные правки → эффекты → водяной знак → экспорт / пакетная обработка.

Полностью написан на C++17 с Qt 6 Widgets. Главное окно — из mainwindow.ui (Qt Designer); панели, просмотрщик,
гистограмма и редактор кривых строятся в коде. Все пиксельные алгоритмы написаны вручную, без OpenCV.

Интерфейс использует настоящее прозрачное стекло: прозрачное окно без рамки, размытие рабочего стола Windows DWM (
акрил/Mica), полупрозрачные панели с бликами. Восемь тем, регулировка прозрачности и размытия.

Тяжёлые циклы распараллелены по строкам/столбцам через QtConcurrent и дружественны к SIMD. Предпросмотр — уменьшенное
изображение, экспорт — полное разрешение, один конвейер. RAW — статический LibRaw, при сбое — встроенный
JPEG-предпросмотр.

Результат — один EXE (статический Qt + статический MinGW runtime), работающий на чистой Windows 10/11 x64 без Qt.

## 2. Интерфейс

Окно состоит из заголовка, левой тёмной панели с 10 вкладками, просмотрщика с плёнкой, гистограммы и редактора кривых
справа и строки состояния. На снимке — реальный интерфейс с пресетом «Кино: бирюза и оранж».

![Вкладка «Плёнка»](docs/assets/film.png)

*Вкладка «Плёнка»*

![О программе](docs/assets/about.png)

*О программе*

## 3. Возможности

У каждой функции есть параметры, элементы интерфейса и сохранение; предпросмотр и экспорт используют один конвейер.

|                              |                                                                                                                                                                                                                                                                                           |
|------------------------------|-------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **Файлы**                    | Открытие одного/нескольких файлов или папки, перетаскивание, буфер обмена, недавние, EXIF. JPG/PNG/BMP/GIF/ICO/TGA/PNM; RAW ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF (полный LibRaw, при сбое — встроенный предпросмотр).                                                                      |
| **Плёнка**                   | 15 плёнок (Portra 400/800, Ektar 100, Gold 200, UltraMax 400, Superia 400, Velvia 50, Provia 100F, Cinestill 800T, Tri-X 400, HP5 400, Acros 100 II, Kodachrome 64, Vista 200, Lomo 800), 7 бумаг; сила, экспозиция, автоэкспонометрия, экспозиция печати, фильтры Y/M, предвспышка, EDR. |
| **Пространственные эффекты** | Зерно (сила/размер/шероховатость/цвет), ореол (сила/масштаб/защита светов), блики, диффузия (чёрная/белая/перламутр), широта сцены, контрастная маска, смягчение объектива, виньетка.                                                                                                     |
| **Тон**                      | Экспозиция, яркость, контраст, света, тени, белые, чёрные, гамма, точки чёрного/белого; основная кривая RGB и кривые R/G/B (монотонная кубическая интерполяция).                                                                                                                          |
| **Цвет**                     | Баланс белого (2000–12000 K, оттенок, RGB-подстройка, серый мир), насыщенность, сочность, сдвиг тона, HSL по 8 диапазонам, баланс теней/средних/светов, раздельное тонирование.                                                                                                           |
| **Детали**                   | Чёткость, текстура, удаление дымки, резкость (сила/радиус/порог), шумоподавление яркости/цвета; свёртки, билатеральное приближение и тёмный канал написаны вручную.                                                                                                                       |
| **Эффекты**                  | Гауссово/динамическое/радиальное размытие, пикселизация, постеризация, псевдоцвет, Sobel, порог (фикс./адаптивный), барельеф, мягкое свечение, дуотон, карандаш, инверсия.                                                                                                                |
| **Инструменты зрения**       | Веса серого, средний фильтр, гамма, пять функций тона, фикс./адаптивный порог, наложение Sobel, поиск лиц по цвету кожи, смягчение/осветление лица.                                                                                                                                       |
| **Геометрия**                | Повороты на 90°, выравнивание (прозрачные углы обрезаются), отражение, кадрирование (свободно/1:1/4:3/3:2/16:9/5:4), изменение размера, цветовое пространство (sRGB/AdobeRGB/ProPhoto/P3/Rec2020).                                                                                        |
| **Водяной знак**             | Текст или изображение; позиции 3×3 и мозаика; шрифт, размер, цвет, прозрачность, поворот, отступ, ширина.                                                                                                                                                                                 |
| **Экспорт**                  | JPG/PNG/BMP/TIFF (8/16 бит)/ICO; качество, размер, шаблон имени, опционально LUT .cube 33³.                                                                                                                                                                                               |
| **Пакет**                    | Добавление файлов/папок, пресет, общая папка/формат/качество, прогресс и журнал.                                                                                                                                                                                                          |
| **Интерфейс**                | Восемь тем, размытие, прозрачность, длинная сторона предпросмотра, потоки, глубина отмены, подсказки клиппинга, параметры экспорта, геометрия окна, недавние файлы — всё сохраняется.                                                                                                     |
| **Правка**                   | Отмена/повтор (объединение 500 мс), копирование/вставка настроек, сброс, пресеты (сохранить/удалить/импорт/экспорт), сравнение до/после, масштаб/панорама, горячие клавиши, перетаскивание.                                                                                               |

## 4. Модули

Интерфейс меняет параметры, движок по ним рендерит. Схема и таблица показывают обязанности и направления вызовов.

![4. Модули](docs/assets/arch_ru.png)

|                              |                                                                                                                                                                       |
|------------------------------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **main.cpp**                 | Вход; метаданные, статические плагины, шрифт, журнал; режимы скриншота/самотеста.                                                                                     |
| **xu_mainwindow**            | Главное окно: mainwindow.ui, панели, действия/клавиши, файлы, отмена, планирование рендера, импорт/экспорт, пакет, темы.                                              |
| **xu_params**                | XuParams: геометрия, ББ, тон, цвет, детали, плёнка, эффекты, зрение, водяной знак, экспорт; JSON/бинарь; кривые.                                                      |
| **xu_engine**                | Движок: геометрия → ББ → экспозиция → плёнка → пространственные эффекты → тон/кривые → цвет → детали → эффекты → зрение → зерно/знак → пространство/размер; кэш, LUT. |
| **xu_image**                 | Ручные операторы: экспозиция, размытие, резкость, шумоподавление, дымка, Sobel, порог, псевдоцвет, барельеф, карандаш, HSL, баланс, гистограмма, пространства.        |
| **xu_film**                  | Библиотека плёнок/бумаг и рендер: характеристические кривые, матрицы, оттенки, предвспышка, Y/M, автоэкспонометрия.                                                   |
| **xu_face**                  | Ручной поиск лиц: кожа на миниатюре, морфология, компоненты, оценка.                                                                                                  |
| **xu_io / xu_exif**          | Ввод/вывод: Qt + LibRaw + встроенный JPEG + ручной TIFF 8/16 бит; EXIF.                                                                                               |
| **xu_settings / xu_presets** | QSettings; встроенные/пользовательские пресеты JSON.                                                                                                                  |
| **xu_theme / xu_glass**      | Восемь тем и стили; DWM-акрил/Mica, скругления, тёмный заголовок.                                                                                                     |
| **xu_widgets**               | Просмотрщик, гистограмма, кривые, стеклянная группа, строки регуляторов, плёнка.                                                                                      |
| **xu_dialogs / xu_batch**    | Окна «О программе», настроек, экспорта, знака, размера; пакетный запуск.                                                                                              |

### 4.1 Цепочки вызовов

- Импорт: openPath → xuLoadImage → setSource → предпросмотр → планирование рендера.
- Правка: обратный вызов → XuParams → markChanged → отмена + 110 мс → фоновый рендер → отображение.
- Экспорт: quickExport → окно → полный рендер → опционально LUT → xuSaveImage.
- Пакет: окно → XuBatchRunner::run → загрузка → рендер → путь → сохранение.
- Пресеты: поиск → applyParams → перестройка панелей → рендер; отмена хранит полные снимки параметров.

## 5. Сборка

Проверено в Windows 10/11 x64 со статическим Qt 6.8.1, MinGW GCC 13.1 и приложенным LibRaw 0.21.2.

**Шаг 1: статическая библиотека LibRaw**

```powershell
qmake libraw.pro "CONFIG-=debug_and_release" "CONFIG+=release" "CONFIG+=staticlib"
mingw32-make -j8
# produces release-x86_64\liblibraw.a
```

**Шаг 2: сборка приложения**

```powershell
$env:PATH="C:\Qt\6.8.1\static-mingw\bin;C:\Qt\Tools\mingw1310_64\bin;"+$env:PATH
qmake XuVisionStudio.pro
mingw32-make -j8
# produces XuVisionStudio.exe (~24.6 MB)
```

Ветка CONFIG += static в .pro автоматически добавляет -static, QTPLUGIN и QT_STATIC_APP — копировать DLL не нужно.

### 5.1 Матрица сборки трёх платформ

Один исходный код, адаптированный условиями qmake; каждый артефакт — один файл без Qt, Ministro и библиотек времени
выполнения.

|                            |                                                                                                            |
|----------------------------|------------------------------------------------------------------------------------------------------------|
| **Windows 10/11 x64**      | Qt 6.8.1 static MinGW + GCC 13.1 → dist/windows/XuVisionStudio_x64.exe                                     |
| **Windows 10/11 x86**      | Qt 5.14.2 static i686 + GCC 7.3 → dist/windows/XuVisionStudio_x86.exe                                      |
| **Linux x86_64**           | Qt 5.14.2 static cross build (NDK Clang 9 + musl) → dist/linux/XuVisionStudio (static ELF, linuxfb or VNC) |
| **Android 9+ arm64-v8a**   | Qt 5.14.2 Android + NDK r21e + JDK 11 → XuVisionStudio_arm64-v8a.apk (signed v1+v2)                        |
| **Android 9+ armeabi-v7a** | Same, 32-bit ABI → XuVisionStudio_armeabi-v7a.apk (signed v1+v2)                                           |

```powershell
# ---------- 0) Dependencies (skip if installed; fetch.py ships in tools/) ----------
python tools\fetch.py https://master.qt.io/archive/qt/5.14/5.14.2/submodules/qtbase-everywhere-src-5.14.2.tar.xz deps\qtbase.tar.xz
python tools\fetch.py https://dl.google.com/android/repository/android-ndk-r21e-windows-x86_64.zip deps\android-ndk-r21e.zip
python tools\fetch.py https://mirrors.huaweicloud.com/gradle/gradle-5.5.1-bin.zip C:\dev\gradle-5.5.1-bin.zip
# JDK 11: use Android Studio's bundled jbr (C:\Program Files\Android\Android Studio\jbr)
# Linux device mkspec and launcher shipped inside the project
Copy-Item XuVisionStudio\platform\linux-musl-zig-g++ C:\qtbuild\qtsrc32\qtbase-everywhere-src-5.14.2\mkspecs\devices\ -Recurse -Force
C:\Qt\Tools\mingw1310_64\bin\gcc.exe -O2 XuVisionStudio\tools\linux_launcher.c -o XuVisionStudio\tools\linux_launcher.exe
Copy-Item XuVisionStudio\tools\linux_launcher.exe XuVisionStudio\tools\linuxcc_launcher.exe -Force
Copy-Item XuVisionStudio\tools\linux_launcher.exe XuVisionStudio\tools\linuxcxx_launcher.exe -Force
Copy-Item XuVisionStudio\tools\linux_launcher.exe XuVisionStudio\tools\linuxlink_launcher.exe -Force

# ---------- Windows x64 (Qt 6.8.1 static) ----------
$env:Path="C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.8.1\static-mingw\bin;"+$env:Path
mkdir build-win64; cd build-win64
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec win32-g++ CONFIG+=release
mingw32-make -j8

# ---------- Windows x86 (Qt 5.14.2 static i686) ----------
$env:Path="C:\Qt\Qt5.14.2\Tools\mingw730_32\bin;C:\Qt\5.14.2-static-mingw73_32\bin;"+$env:Path
mkdir build-win32; cd build-win32
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec win32-g++ CONFIG+=release
mingw32-make -j8

# ---------- Linux x86_64 (Qt 5.14.2 static musl, NDK Clang cross build) ----------
mkdir C:\qtbuild\qtlinux; cd C:\qtbuild\qtlinux
C:\qtbuild\qtsrc32\qtbase-everywhere-src-5.14.2\configure.bat -prefix C:/Qt/5.14.2-static-musl -static -release -opensource -confirm-license -device linux-musl-zig-g++ -device-option CROSS_COMPILE=x86_64-linux-musl- -nomake examples -nomake tests -no-opengl -no-icu -no-dbus -no-xcb -no-eglfs -no-cups -no-gtk -no-pkg-config -no-strip
mingw32-make -j8; mingw32-make install
mkdir build-linux; cd build-linux
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec devices/linux-musl-zig-g++ CONFIG+=release
mingw32-make -j8

# ---------- Android (Qt 5.14.2 Android + NDK r21e) ----------
$env:ANDROID_NDK_ROOT="C:\Android\android-ndk-r21e"
$env:ANDROID_SDK_ROOT="C:\Users\Happy\AppData\Local\Android\Sdk"
$env:JAVA_HOME="C:\Program Files\Android\Android Studio\jbr"
qmake ..\XuVisionStudio\XuVisionStudio.pro -spec android-clang "ANDROID_ABIS=arm64-v8a" CONFIG+=release
mingw32-make -j8
androiddeployqt --input android-XuVisionStudio-deployment-settings.json --output android-build --apk dist\XuVisionStudio_arm64-v8a.apk --android-platform android-28 --release
java -jar apksigner.jar sign --ks XuVisionStudio.keystore --ks-pass pass:xumou2026 --ks-key-alias xumou --key-pass pass:xumou2026 --v1-signing-enabled true --v2-signing-enabled true --out dist\XuVisionStudio_arm64-v8a.apk dist\XuVisionStudio_arm64-v8a_unsigned.apk
```

```bash
# ---------- Linux: static ELF / zero dependency ----------
chmod +x dist/linux/XuVisionStudio
file dist/linux/XuVisionStudio
ldd dist/linux/XuVisionStudio          # must print: not a dynamic executable
./dist/linux/XuVisionStudio --self-test DSC09175.JPG out.jpg
sudo ./dist/linux/XuVisionStudio -platform linuxfb   # run from a text console (Ctrl+Alt+F3)
./dist/linux/XuVisionStudio -platform vnc:size=1500x920:port=5900   # GUI over VNC, no X11 needed

# ---------- Android: signature, ABI, no Ministro ----------
aapt dump badging dist\android\XuVisionStudio_arm64-v8a.apk | findstr sdkVersion
java -jar apksigner.jar verify --verbose dist\android\XuVisionStudio_arm64-v8a.apk
adb install -r dist\android\XuVisionStudio_arm64-v8a.apk
```

## 6. Один файл и нулевые зависимости

EXE статически связывает Qt6Core/Gui/Widgets/Concurrent, LibRaw, runtime MinGW, плагины JPEG/GIF/ICO и платформу
Windows.

Проверка 1: objdump -p XuVisionStudio.exe | findstr "DLL Name" должен показать только системные DLL (KERNEL32, USER32,
GDI32, SHELL32, ADVAPI32, ole32, dwmapi…), без Qt6*.dll, libgcc, libstdc++, libwinpthread.

Проверка 2: скопировать EXE на чистую Windows 10/11 x64 VM без Qt и компилятора, открыть, обработать, экспортировать.

Проверка 3: XuVisionStudio.exe --self-test photo.jpg out.jpg должен вывести SELF_TEST_OK; --lut-test out.cube проверяет
LUT.

```powershell
objdump -p .\XuVisionStudio.exe | findstr "DLL Name"
.\XuVisionStudio.exe --self-test .\photo.jpg .\out.jpg
.\XuVisionStudio.exe --self-test .\photo.jpg .\out16.tif --16bit
.\XuVisionStudio.exe --lut-test .\look.cube
```

## 7. Использование

1. Нажмите «Открыть» или перетащите файлы. Можно несколько; плёнка показывает миниатюры.
2. Левая панель: Быстро, Плёнка, Тон, Цвет, Детали, Эффекты, Зрение, Пресеты.
3. Гистограмма в реальном времени; кривые RGB/R/G/B: тянуть, клик — добавить, правый клик — удалить.
4. Обратная косая черта — сравнение до/после; W — пипетка баланса белого.
5. Ctrl+E — экспорт (16-бит TIFF, размер, знак, LUT .cube 33³).
6. Ctrl+B — пакетная обработка с текущими настройками или пресетом.

### 7.1 Горячие клавиши

|                            |                                 |
|----------------------------|---------------------------------|
| `Ctrl+O / Ctrl+S / Ctrl+E` | Открыть / Сохранить / Экспорт   |
| `Ctrl+B`                   | Пакетная обработка              |
| `Ctrl+Z / Ctrl+Y`          | Отмена / Повтор                 |
| `Ctrl+0 / Ctrl+1`          | Вписать / 100 %                 |
| `Ctrl++ / Ctrl+-`          | Увеличить / Уменьшить           |
| `\`                        | Сравнение до/после              |
| `W / F`                    | Пипетка ББ / Лица               |
| `← / →`                    | Предыдущее / следующее          |
| `F11 / Ctrl+,`             | Полный экран / Настройки        |
| `Ctrl+Alt+C / Ctrl+Alt+V`  | Копировать / вставить настройки |

## 8. Настройки

- Настройки хранятся QSettings в HKEY_CURRENT_USER\Software\XuMou Studio\XuVisionStudio.
- Пресеты: %APPDATA%\XuMou Studio\XuVisionStudio\presets (JSON).
- Журнал: %USERPROFILE%\XuVisionStudio\logs\xu_vision.log; необработанные исключения фиксируются.
- Геометрия окна, тема, прозрачность, предпросмотр, потоки, отмена, экспорт и недавние файлы восстанавливаются.

## 9. Устранение неполадок

- RAW не открывается: сначала LibRaw, затем встроенный JPEG; иначе проверьте файл или конвертируйте в DNG/TIFF.
- Нет размытия: включите «Прозрачные эффекты» в параметрах Windows. RDP и часть VM не поддерживают DWM-размытие;
  прозрачность остаётся настоящей.
- TIFF не открывается: стандартный несжатый RGB TIFF 8/16 бит; при необходимости используйте PNG.
- Экспорт медленный: полный рендер — попиксельный CPU; ~10 с для 24 МП нормально.
- Текст размыт: масштаб Windows 100–150 %; высокая DPI поддерживается.
- Сбой: смотрите журнал (аргументы, ошибки, шаги).

## 10. Лицензия

- Проект под GPL-3.0-or-later; из-за статического Qt всё распространяется GPL-совместимо, исходники приложены.
- Qt 6.8.1: LGPL-3.0 / GPL-3.0; GPL из-за статической линковки.
- LibRaw 0.21.2: LGPL-2.1 / CDDL-1.0, статически.
- Названия плёнок/бумаг описывают вид; товарные знаки принадлежат владельцам.
- Подпись: Сюй Моу, только в «О программе» и комментариях.

## 11. Две версии

- Версия 1 XuVisionStudio: английские идентификаторы; EXE XuVisionStudio.exe.
- Версия 2 XuVisionStudio-ZH: классы/функции/члены/параметры/ключевые слова/типы на китайском (xu_cn_keywords.h);
  функции идентичны; EXE XuVisionStudioZH.exe.
- Обе собираются независимо в один EXE и могут стоять рядом; настройки и пресеты раздельны.

> Документ относится к редакции XuVisionStudio-ZH. Команды те же; отличаются имя EXE и идентификаторы.

## 12. Структура

- src/: исходники C++.
- ui/mainwindow.ui: главное окно Qt Designer.
- res/: app.ico и ресурсы.
- third_party/libraw/: LibRaw 0.21.2 и статическая библиотека.
- docs/assets/: скриншоты и схема.
- tools/: генераторы (китайская версия, документация).
- README*.md / README*.docx / README*.ppt: документация на 7 языках.

---

Спасибо за использование XuVision Studio. Пусть оно помогает превращать увиденное в желанную фотографию.
