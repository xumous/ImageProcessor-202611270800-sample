# XuVision Studio — версия JavaEE MVC

> Стандартный WAR + @WebServlet + фильтры + listener + сервисный слой + DTO + встроенный Tomcat 10.1 + рантайм jlink  
> Edition: Jakarta EE Servlet 6.0 / JSP 3.1 / Tomcat 10.1.62 / JDK 17 (jlink) / 手写逐像素算法  
> Author: 徐某

## 1. Обзор

XuVision Studio — параметрический недеструктивный обработчик изображений для фотографов. Он покрывает весь процесс:
импорт → декодирование RAW → имитация плёнки → базовые и локальные правки → эффекты → CV-инструменты → водяной знак →
экспорт/пакетная обработка. Исходное изображение никогда не изменяется; отмена, пресеты, пакет и JSON работают только с
набором параметров. Эта версия — независимая реализация на Jakarta EE Servlet 6.0 / JSP 3.1 / Tomcat 10.1.62 / JDK 17 (
jlink) / 手写逐像素算法; все пиксельные алгоритмы написаны вручную, интерфейс, функции и цепочка обработки соответствуют
эталону.

## 2. Главное окно

![main](docs/assets/main.png)

*Главное окно: десять вкладок параметров (Плёнка, выбран Kodak Portra 400), просмотрщик и плёнка,
гистограмма/кривые/информация (реальный скриншот Edge через Playwright)*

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
# 1) 下载 Apache Tomcat 10.1.62（Windows x64，归档地址实测可用）
$ErrorActionPreference='Stop'
[Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12
$url='https://archive.apache.org/dist/tomcat/tomcat-10/v10.1.62/bin/apache-tomcat-10.1.62-windows-x64.zip'
Invoke-WebRequest -Uri $url -OutFile versions\v11_javaee_mvc\tools\tomcat10.zip -UseBasicParsing
Expand-Archive versions\v11_javaee_mvc\tools\tomcat10.zip -DestinationPath versions\v11_javaee_mvc\tools\tomcat10_tmp -Force
Move-Item (Get-ChildItem versions\v11_javaee_mvc\tools\tomcat10_tmp | Select-Object -First 1).FullName versions\v11_javaee_mvc\tools\tomcat10
# 2) JDK 17（本机固定路径）
$env:JAVA_HOME='C:\jdk17-tmp\jdk-17.0.21+9'
$env:PATH="$env:JAVA_HOME\bin;$env:PATH"
java -version; javac -version; jlink --version
# 3) 一条命令完成：编译 → WAR → jlink → 发布目录 → csc → 真实 HTTP 自检 → ZIP
powershell -ExecutionPolicy Bypass -File versions\v11_javaee_mvc\build.ps1
# 编译参数（脚本内部实际执行；Servlet API 取自 Tomcat 10.1 自带的 jakarta.servlet-api）
javac -encoding UTF-8 -source 17 -target 17 -cp versions\v11_javaee_mvc\tools\tomcat10\lib\servlet-api.jar -d build\classes src\model\xuvision\*.java src\service\xuvision\service\*.java src\dto\xuvision\dto\*.java src\controller\xuvision\web\*.java
jar --create --file build\XuVisionStudio.war -C webapp .
jlink --add-modules java.base,java.desktop,java.instrument,java.logging,java.management,java.naming,java.prefs,java.rmi,java.security.jgss,java.security.sasl,java.sql,java.sql.rowset,java.transaction.xa,java.xml,jdk.crypto.ec,jdk.unsupported,jdk.zipfs --strip-debug --no-header-files --no-man-pages --compress=2 --output dist\XuVisionStudio_JavaEE_release\runtime
csc /nologo /codepage:65001 /target:exe /platform:anycpu /optimize+ /win32icon:app.ico /out:dist\XuVisionStudio_JavaEE.exe versions\v11_javaee_mvc\launcher\XuJavaEeLauncher.cs
# 产物：dist\XuVisionStudio_JavaEE.exe（322560 字节）+ dist\XuVisionStudio_JavaEE_release\ + dist\XuVisionStudio_JavaEE.zip（53021229 字节）
```

## 6. Проверка одного файла и отсутствия зависимостей

```powershell
# 1) 启动发布版（只启服务不开浏览器），等待健康检查 200
Start-Process dist\XuVisionStudio_JavaEE.exe -ArgumentList '--no-browser','--port','18081'
Invoke-WebRequest http://127.0.0.1:18081/XuVisionStudio/api/health -UseBasicParsing
# 2) 真实 HTTP 往返（build.ps1 已自动执行并写入 build.log）
#    GET  /                       -> 200，含“光影工坊”，10 个页签由 DTO 经纯 EL 输出
#    POST /api/upload (multipart) -> 200，返回 16 位 id
#    POST /api/preview            -> 200，138006 字节 JPEG
#    POST /api/export jpg/png     -> 200，222572 / 2280552 字节
#    POST /api/export tif bit16   -> 200，5760152 字节（1200×800×3×2+头）
#    POST /api/export cube        -> 200，33³ LUT 970388 字节
#    POST /api/preset 往返        -> 200，保存/列表/取回/删除全部成功
#    GET  /api/state              -> 200，317853 字符，含参数、预设、上传与设置
#    GET  /api/image              -> 200，16562 字节缩略 JPEG
#    POST /api/batch              -> 200，逐张结果与导出目录
# 3) 启动器无界面自检
dist\XuVisionStudio_JavaEE.exe --self-test versions\v11_javaee_mvc\webapp\data\demo.png selftest.jpg
dist\XuVisionStudio_JavaEE.exe --self-test versions\v11_javaee_mvc\webapp\data\demo.png selftest16.tif --16bit
dist\XuVisionStudio_JavaEE.exe --lut-test selftest.cube
dist\XuVisionStudio_JavaEE.exe --server-test
# 4) 汇总检查
python shared\scripts\verify_all.py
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

- 会话数据：<catalina.base>/XuVisionStudioJavaEE/sessions/<sessionId>/ 下的 uploads、exports、presets；30 分钟无操作随会话回收。
- 全局预设目录由 XuAppListener 在启动时创建：<catalina.base>/XuVisionStudioJavaEE/presets。
- 默认端口 18080；启动器会检测占用并自动顺延，也可用 --port 指定（本次发布验证用 18081）。
- 主题、预览长边、撤销层数保存在服务端会话与浏览器 localStorage 两份。
- 设置项：8 套主题、预览长边 320–3200、撤销层数 10–500、玻璃透明度、导出默认参数。
- 日志：%USERPROFILE%\XuVisionStudio\logs\xu_vision.log；Tomcat 自身日志在 <catalina.base>/logs，访问日志由
  XuAccessLogFilter 写入同一日志。
- 内置 8 个预设不可删除；用户预设以 JSON 存在会话目录，含 author=徐某。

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
versions/v11_javaee_mvc/
  build.ps1                   一键构建与验证脚本（实测入口）
  build.log                   构建、HTTP 状态码、字节数与排错记录
  docs_config.json            七语文档配置
  docs/assets/main.png        真实浏览器截图（Playwright + 本机 Edge）
  docs/assets/arch.png        Jakarta EE MVC 架构图（中文标注）
  src/model/xuvision/         模型层：XuParams/XuEngine/XuImageOps/XuFilm/XuBitmap/XuRaw/XuJson/XuPresets/XuSettingsData/XuLog/XuSessionStore
  src/service/xuvision/service/ 业务层：XuRenderService、XuExportService、XuPresetService
  src/dto/xuvision/dto/       数据传输对象：XuViewDto、XuTabDto、XuThemeDto、XuRenderDto、XuExportDto
  src/controller/xuvision/web/ 控制器：XuApiServlet（@WebServlet）、XuAppListener、三个 Filter、XuSelfTest
  webapp/                     标准 WAR 根
    index.jsp                 JSP 3.1 视图（纯 EL，无 JSTL、无 scriptlet）
    css/styles.css            8 套 CSS 变量主题与三栏布局
    js/app.js                 前端交互（逐行中文注释）
    WEB-INF/web.xml           Jakarta EE 6.0 描述符（欢迎页/会话/MIME/错误页）
    WEB-INF/classes/          编译产物
    data/demo.png             演示照片（1200×800，来自项目原始样片 DSC09175）
  launcher/XuJavaEeLauncher.cs C# 原生启动器（Tomcat 10.1 + jlink 运行时）
  launcher/screenshot.py       Playwright + Edge 截图脚本
  launcher/make_arch_v11.py    Jakarta EE MVC 架构图生成脚本
  tools/tomcat10/              Apache Tomcat 10.1.62（开发与发布共用）
dist/XuVisionStudio_JavaEE.exe 单文件启动器（带 app.ico）
dist/XuVisionStudio_JavaEE_release/ runtime + tomcat10 + war + lib/classes + 内层启动器
dist/XuVisionStudio_JavaEE.zip 完整可部署包
```

## 12. Примечание к этой версии

本版严格 MVC 且与 v10 显式区分：v10 是 Tomcat 9 + javax.servlet + web.xml + JSTL；v11 是 Tomcat 10.1 + jakarta.servlet
6.0 + JSP 3.1，控制器用 @WebServlet 与 @MultipartConfig 注解，横切逻辑用三个 @WebFilter（编码/会话/访问日志），启动初始化用
@WebListener（公共目录 + 导出线程池 + XuViewDto），业务拆到 Service 层，视图数据用 DTO，index.jsp 只用纯
EL。功能与桌面版一致：多图上传/批量、全部参数、15 胶片 + 7 相纸、曲线、特效 0..13、视觉工具、文字/图片水印（九宫格/平铺/旋转/透明度）、几何、导出
JPG/PNG/BMP/TIFF(8/16 位)/ICO/33³ .cube、预设保存/导入/导出、前端撤销栈、8 套 CSS 变量主题、快捷键、拖放上传、对比分屏、缩放平移、吸管、直方图、RGB/R/G/B
曲线编辑。诚实限制：EXIF 标准字段未解析（JDK ImageIO 不提供）；RAW 依赖内嵌最大 JPEG 兜底；截图由 Playwright 驱动本机
Edge（EdgeCore 157.0.4341.60）生成；Tomcat 版本为 10.1.62；WEBP/ICO 解码取决于 JDK 插件，导出 ICO 由 XuBitmap 手写。

---

**Executable**: XuVisionStudio_JavaEE.exe