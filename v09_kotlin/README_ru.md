# XuVision Studio — версия Kotlin / JVM / Swing

> Kotlin 重写 UI、原样复用 Java 引擎的桌面图像处理器 · 使用、构建与发布手册  
> Edition: Kotlin 2.1.20 / JVM 17 / Swing(AWT) / Java 引擎互操作  
> Author: 徐某

## 1. Обзор

XuVision Studio — параметрический недеструктивный обработчик изображений для фотографов. Он покрывает весь процесс:
импорт → декодирование RAW → имитация плёнки → базовые и локальные правки → эффекты → CV-инструменты → водяной знак →
экспорт/пакетная обработка. Исходное изображение никогда не изменяется; отмена, пресеты, пакет и JSON работают только с
набором параметров. Эта версия — независимая реализация на Kotlin 2.1.20 / JVM 17 / Swing(AWT) / Java 引擎互操作; все
пиксельные алгоритмы написаны вручную, интерфейс, функции и цепочка обработки соответствуют эталону.

## 2. Главное окно

![main](docs/assets/main.png)

*主界面：左侧竖排 10 个参数页签、中央查看器与胶片条、右侧直方图/四通道曲线/信息、底部状态栏*

## 3. Полный список возможностей

- Файлы и импорт: один/несколько/папка, перетаскивание, вставка из буфера, недавние файлы, EXIF;
  JPG/PNG/BMP/GIF/TIF/ICO; RAW (ARW/NEF/DNG/CR2/CR3/RAF/ORF/RW2/PEF) полностью декодируются при наличии LibRaw, иначе
  извлекается самый большой встроенный JPEG-превью.
- Имитация плёнки: 15 плёнок (Portra 400/800, Ektar 100, Gold 200, UltraMax 400, Superia 400, Velvia 50, Provia 100F,
  Cinestill 800T, Tri-X 400, HP5 Plus 400, Acros 100 II, Kodachrome 64, Vista 200, Lomo 800) + 7 бумаг; сила, экспозиция
  плёнки, автометраж, экспозиция увеличителя, Y/M-фильтры, предвспышка, EDR.
- Пространственные эффекты: зерно (сила/размер/шероховатость/доля цвета), ореол, блики, диффузия (
  чёрная/белая/перламутр), широта сцены, контрастная маска, размытие объектива, виньетка.
- Тон: экспозиция, яркость, контраст, света, тени, белые/чёрные уровни, гамма, входная чёрная/белая точка; мастер-кривая
  RGB и кривые R/G/B (монотонная кубическая, без перелёта).
- Цвет: баланс белого (2000–12000K, оттенок, подстройка RGB, авто по серому миру), насыщенность, вибранс, сдвиг оттенка,
  HSL 8 зон, трёхзонный баланс, раздельное тонирование.
- Детали: чёткость, текстура, удаление дымки, резкость (сила/радиус/порог), шумоподавление яркости и цветности; всё
  написано вручную (свёртка/билатеральное/тёмный канал).
- Эффекты: размытие по Гауссу, смаз, радиальное размытие, пикселизация, постеризация, псевдоцвет, Sobel, порог (
  фикс./адаптивный), барельеф, мягкое свечение, дуотон, карандаш, инверсия.
- CV-инструменты: свои веса серого, средний фильтр, гамма, пять тоновых функций (
  лог/инверсия/кусочно-линейная/постеризация/псевдоцвет), фикс./адаптивный порог, наложение Sobel, поиск лица по тону
  кожи, смягчение/осветление лица.
- Геометрия: поворот на 90°, выравнивание (автообрезка прозрачных углов), отражение, нормализованная обрезка, изменение
  размера, цветовые пространства (sRGB/AdobeRGB/ProPhoto/DisplayP3/Rec2020).
- Водяной знак: текст или изображение; позиции 3×3 и мозаика; шрифт, размер, цвет, прозрачность, поворот, отступ, доля
  ширины изображения.
- Экспорт: JPG/PNG/BMP/TIFF (8/16 бит)/ICO; качество JPEG, размер, шаблон имени (%name% %film% %paper% %date% %time%
  %index%); опционально 33³ .cube 3D LUT.
- Пакетная обработка: добавление файлов/папок, пресет, папка/формат/качество вывода, прогресс и журнал по каждому
  изображению.
- Интерфейс и конфигурация: 8 тем, длинная сторона превью, число потоков, глубина отмены, экспорт по умолчанию,
  геометрия окна, недавние файлы — всё сохраняется.
- Редактирование: отмена/повтор (объединение 500 мс), копирование/вставка настроек, сброс всего, пресеты (
  сохранить/удалить/импорт/экспорт), сравнение до/после, масштаб/панорама, горячие клавиши, перетаскивание.

## 4. Модули и связи вызовов

![arch](docs/assets/arch.png)

|                          |                                                                                                                                                                                                 |
|--------------------------|-------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **Главное окно**         | загружает интерфейс, строит десять вкладок параметров, связывает действия/горячие клавиши и управляет файлами, стеком отмены, планированием рендера, импортом/экспортом, пакетом и темами.      |
| **Набор параметров**     | все поля геометрии, баланса белого, тона, цвета, деталей, плёнки, эффектов, CV, водяного знака, экспорта; JSON-сериализация; математика кривых.                                                 |
| **Движок рендера**       | геометрия → WB → экспозиция → плёнка → пространственные эффекты → тон/кривые → цвет → детали → эффекты → CV → зерно → водяной знак → цветовое пространство → размер; кеш превью; запекание LUT. |
| **Пиксельные операторы** | экспозиция, размытие, резкость, шумоподавление, дымка, Sobel, порог, псевдоцвет, барельеф, карандаш, HSL, цветовой баланс, гистограмма, цветовые пространства.                                  |
| **Библиотека плёнок**    | характеристические кривые, цветовые матрицы, тонирование, предвспышка, Y/M-фильтры, автометраж; 15 плёнок + 7 бумаг.                                                                            |
| **Поиск лица**           | сегментация кожи на миниатюре, связные компоненты, оценка пропорций/площади; смягчение и осветление лица.                                                                                       |
| **Файлы и RAW**          | декодирование обычных форматов; резерв — самый большой встроенный JPEG; собственная запись TIFF 8/16 бит.                                                                                       |
| **Пресеты и настройки**  | 8 встроенных; сохранение/удаление/импорт/экспорт пользовательских JSON; постоянные настройки и недавние файлы.                                                                                  |
| **Темы и стекло**        | 8 тем; тёмная строка заголовка Windows; полупрозрачные панели и скругления.                                                                                                                     |
| **Виджеты и диалоги**    | просмотрщик, гистограмма, редактор кривых, стеклянные секции, строки слайдеров/чекбоксов/комбо/цвета, плёнка, о программе/настройки/экспорт/пакет.                                              |
| **Пакет**                | добавление файлов/папок, пресет, единый вывод, прогресс и журнал по каждому изображению.                                                                                                        |
| **Самопроверка и LUT**   | --self-test прогоняет весь конвейер без интерфейса; --lut-test создаёт 33³ .cube.                                                                                                               |

## 5. Зависимости и сборка (проверено)

```powershell
$env:JAVA_HOME = "C:\jdk17-tmp\jdk-17.0.21+9"; $env:PATH = "$env:JAVA_HOME\bin;$env:PATH"
$env:JAVA_OPTS = "-Xmx1200M -Xms128M"   # kotlinc.bat 使用 JAVA_OPTS 控制编译器堆
# 一键构建（在仓库根执行，脚本内部完成下列全部步骤）
powershell -NoProfile -ExecutionPolicy Bypass -File versions\v09_kotlin\build.ps1
# 构建脚本内部实际执行的命令（可逐条复现）
javac -encoding UTF-8 -d versions\v09_kotlin\build\classes (Get-ChildItem versions\v09_kotlin\src\xuvision\*.java).FullName
versions\v09_kotlin\tools\kotlinc\bin\kotlinc.bat -jvm-target 17 -classpath versions\v09_kotlin\build\classes -d versions\v09_kotlin\build\classes (Get-ChildItem versions\v09_kotlin\src\xuvision\*.kt).FullName
jar xf versions\v09_kotlin\tools\kotlinc\lib\kotlin-stdlib.jar   # 在 build\classes 内执行，打成胖 jar
jar --create --file versions\v09_kotlin\build\jarinput\XuVisionStudio_Kotlin.jar --main-class xuvision.MainKt -C versions\v09_kotlin\build\classes .
jlink --add-modules java.base,java.desktop,java.logging,java.xml,java.prefs,jdk.unsupported --strip-debug --no-header-files --no-man-pages --compress=2 --output versions\v09_kotlin\build\runtime
C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe /nologo /codepage:65001 /target:exe /main:XuVisionKotlin.ReleaseLauncher /out:dist\XuVisionStudio_Kotlin_release\XuVisionStudio_Kotlin.exe /win32icon:app.ico /reference:System.Windows.Forms.dll versions\v09_kotlin\launcher\Launcher.cs
C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe /nologo /codepage:65001 /target:exe /main:XuVisionKotlin.Launcher /out:dist\XuVisionStudio_Kotlin.exe /win32icon:app.ico /reference:System.Windows.Forms.dll versions\v09_kotlin\launcher\Launcher.cs
# 产物：dist\XuVisionStudio_Kotlin.exe（带 app.ico 的原生启动器） + dist\XuVisionStudio_Kotlin_release\（runtime + app jar + 内层启动器，约 44 MB）
```

## 6. Проверка одного файла и отсутствия зависимостей

```powershell
$R = "C:\Users\Happy\Pictures\watermark\ImageProcessor-202611232146-rewrite"
& "$R\dist\XuVisionStudio_Kotlin.exe" --self-test "$R\docs_assets_csharp\main_crop.png" "$R\versions\v09_kotlin\build\selftest.jpg"
& "$R\dist\XuVisionStudio_Kotlin.exe" --self-test "$R\docs_assets_csharp\main_crop.png" "$R\versions\v09_kotlin\build\selftest16.tif" --16bit
& "$R\dist\XuVisionStudio_Kotlin.exe" --lut-test "$R\versions\v09_kotlin\build\look.cube"
Start-Process -FilePath "$R\dist\XuVisionStudio_Kotlin.exe"   # 无参数进入 GUI
```

- Скопируйте только EXE на Windows 10/11 x64 без runtime/компилятора (или в чистую ВМ). Двойной щелчок: открытие, правка
  и экспорт должны работать.
- Проверьте зависимости: только системные DLL, без runtime языка и сторонних DLL (кроме документированной версии с
  боковой папкой, которая никогда не пишет в системные каталоги).
- Автотест без интерфейса: --self-test вход выход выполняет весь конвейер и печатает SELF_TEST_OK; --lut-test создаёт
  .cube.

## 7. Использование и горячие клавиши

1. Нажмите «Открыть» или перетащите файлы в окно; поддерживается множественный выбор, плёнка показывает миниатюры.
2. Используйте вкладки слева: Быстро — тон, Плёнка — плёнка/бумага, Тон — кривые, Цвет — HSL, Детали — резкость/шум,
   Эффекты — стили, CV — алгоритмы, Пресеты — луки.
3. Гистограмма показывает RGB/яркость в реальном времени; редактор кривых поддерживает RGB/R/G/B: тяните левой кнопкой,
   клик добавляет точку, правый клик удаляет.
4. Обратный слэш — сравнение до/после; W — пипетка баланса белого, щёлкните нейтрально-серую область.
5. Ctrl+E — экспорт; в диалоге доступны 16-битный TIFF, размер, водяной знак и 33³ .cube LUT.
6. Ctrl+B — пакетная обработка с текущими правками или любым пресетом.
7. Настройки и пресеты сохраняются; тема, окно, недавние файлы и параметры экспорта восстанавливаются при следующем
   запуске.

| Key                        | Action                          |
|----------------------------|---------------------------------|
| `Ctrl+O / Ctrl+S / Ctrl+E` | Открыть / Сохранить / Экспорт   |
| `Ctrl+B`                   | Пакет                           |
| `Ctrl+Z / Ctrl+Y`          | Отмена / Повтор                 |
| `Ctrl+0 / Ctrl+1`          | Вписать / 100%                  |
| `Ctrl++ / Ctrl+-`          | Увеличить / Уменьшить           |
| `\`                        | До/после                        |
| `W / F`                    | Пипетка ББ / Лицо               |
| `← / →`                    | Назад / Вперёд                  |
| `F11 / Ctrl+,`             | Полный экран / Настройки        |
| `Ctrl+Alt+C / Ctrl+Alt+V`  | Копировать / Вставить настройки |

## 8. Настройки, пресеты и журналы

- 设置与最近文件：%APPDATA%\XuMou Studio\XuVisionStudio\settings.json（若 %APPDATA% 不可用则退回用户主目录）
- 用户预设：%APPDATA%\XuMou Studio\XuVisionStudio\presets\*.json（含 author=徐某）
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log（打开/保存/导出与未处理异常追加记录）
- 启动链：dist\XuVisionStudio_Kotlin.exe → XuVisionStudio_Kotlin_release\XuVisionStudio_Kotlin.exe → runtime\bin\java(w)
  .exe -cp app\XuVisionStudio_Kotlin.jar xuvision.MainKt
- 命令行模式下内层启动器调用 java.exe 并等待，--self-test / --lut-test 的输出与退出码会原样回传终端；GUI 模式调用
  javaw.exe 并隐藏控制台。
- 运行时由 jlink 裁剪（java.base/java.desktop/java.logging/java.xml/java.prefs/jdk.unsupported），约 44 MB，全部位于 EXE 同级的
  XuVisionStudio_Kotlin_release 文件夹，不写系统目录与注册表。

## 9. Устранение неполадок

- RAW не открывается: сначала полное декодирование, затем самый большой встроенный JPEG; иначе проверьте файл или
  экспортируйте DNG/TIFF в ПО производителя.
- Стекло не размывается: включите Параметры → Персонализация → Цвета → Эффекты прозрачности; RDP/некоторые ВМ не
  поддерживают DWM-размытие, но прозрачность остаётся.
- TIFF не открывается: записывается стандартный несжатый RGB TIFF; используйте PNG, если просмотрщик отказывается.
- Экспорт медленный: попиксельная CPU-обработка в полном разрешении; ~10 с для 24 МП — норма. Сначала настройте на
  уменьшенном превью.
- Текст выглядит мягко: держите масштаб Windows 100–150 %; приложение поддерживает high-DPI.

## 10. Лицензия и сторонние компоненты

Распространяется по GPL-3.0-or-later; сторонние компоненты (Qt, LibRaw и др.) следуют своим лицензиям. Названия
плёнок/бумаг описывают только вид; товарные знаки принадлежат владельцам. Автор: 徐某 (Сюй Моу).

## 11. Структура каталогов

```text
v09_kotlin/
├─ src/xuvision/Main.kt           入口：GUI / --self-test / --lut-test（Kotlin 重写，MainKt）
├─ src/xuvision/XuMainFrame.kt    主窗口：菜单/工具栏/10 页签/撤销/渲染调度/导入导出（Kotlin 重写）
├─ src/xuvision/XuWidgets.kt      自绘控件：滑块行/开关/下拉/直方图/曲线编辑器/查看器/胶片条（Kotlin 重写）
├─ src/xuvision/XuDialogs.kt      关于/首选项/导出/批量/输入框（Kotlin 重写）
├─ src/xuvision/XuMath.java       公共数学（原样复用，保留逐行注释）
├─ src/xuvision/XuJson.java       手写 JSON 解析与输出（原样复用）
├─ src/xuvision/XuParams.java     参数表、Fritsch-Carlson 曲线、JSON 序列化（原样复用）
├─ src/xuvision/XuBitmap.java     位图容器、缩放/旋转/裁剪/保存/ICO/16 位 TIFF 辅助（原样复用）
├─ src/xuvision/XuRaw.java        RAW 内嵌最大 JPEG 预览提取（原样复用）
├─ src/xuvision/XuImageOps.java   全部手写像素算子 + 直方图（原样复用）
├─ src/xuvision/XuFilm.java       15 款胶片 + 7 款相纸资料与渲染（原样复用）
├─ src/xuvision/XuEngine.java     渲染流水线、水印、人脸、LUT、16 位 TIFF（原样复用）
├─ src/xuvision/XuPresets.java    内置/用户预设的保存、删除、导入、导出（原样复用）
├─ src/xuvision/XuSettingsData.java 设置持久化（原样复用）
├─ src/xuvision/XuTheme.java      8 套主题与递归换肤（原样复用）
├─ src/xuvision/XuLog.java        日志写入（原样复用）
├─ launcher/Launcher.cs           两个原生启动器：dist 转发器 + release 内层 JVM 启动器
├─ tools/kotlinc/                 Kotlin 2.1.20 编译器（构建期使用，不随产物发布）
├─ build.ps1                      完整可复现构建脚本（javac→kotlinc→jar→jlink→csc）
├─ build.log                      最近一次构建的真实日志
├─ docs/assets/main.png           主界面截图（文档配图）
├─ docs/assets/arch.png           Kotlin 模块结构中文架构图
├─ README*.md / .docx / .ppt(x)   七语文档（zh 默认 + en/ja/fr/ko/de/ru）
└─ 仓库根 dist/                   XuVisionStudio_Kotlin.exe + XuVisionStudio_Kotlin_release/（最终交付）
```

## 12. Примечание к этой версии

本版用 Kotlin 2.1.20 重写全部界面层（Main.kt / XuMainFrame.kt / XuWidgets.kt / XuDialogs.kt），Java
引擎（XuMath/XuJson/XuParams/XuBitmap/XuRaw/XuImageOps/XuFilm/XuEngine/XuPresets/XuSettingsData/XuTheme/XuLog）原样复用并保留逐行中文注释与徐某署名。构建链已实际执行：javac
编译 12 个 Java 引擎文件通过；kotlinc 以 -jvm-target 17、classpath 指向 javac 输出编译 4 个 Kotlin 文件通过；jar 打成含
kotlin-stdlib 的胖 jar（约 1.92 MB，Main-Class=xuvision.MainKt）；jlink 成功裁剪运行时约 44 MB；csc 两次编译 Launcher.cs 生成
dist 根启动器与 release 内层启动器（均带 app.ico）。实测 --self-test 输出 SELF_TEST_OK .../selftest.jpg 1065x801；--16bit 输出
SELF_TEST_OK .../selftest16.tif 1065x801（5,118,542 字节标准小端 RGB TIFF）；--lut-test 输出 LUT_TEST_OK
.../look.cube（970,388 字节，33³ 共 35937 行数据）；无参数启动后进程 javaw 存活、窗口标题为“光影工坊 XuVision Studio · Kotlin
版 · 徐某”、Responding=True，并用 PrintWindow 截图核对了 10 页签、查看器、胶片条、直方图、四通道曲线与状态栏。释放路线：dist
根启动器只负责把参数转交给同级 XuVisionStudio_Kotlin_release\XuVisionStudio_Kotlin.exe；内层启动器再调用同文件夹内的
jlink runtime 与 app jar，绝不写系统目录与注册表。

---

**Executable**: XuVisionStudio_Kotlin.exe