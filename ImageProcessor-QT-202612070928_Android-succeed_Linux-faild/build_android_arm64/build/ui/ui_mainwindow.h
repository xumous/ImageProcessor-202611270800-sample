/********************************************************************************
** Form generated from reading UI file 'mainwindow.ui'
**
** Created by: Qt User Interface Compiler version 5.14.2
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_MAINWINDOW_H
#define UI_MAINWINDOW_H

#include <QtCore/QVariant>
#include <QtGui/QIcon>
#include <QtWidgets/QAction>
#include <QtWidgets/QApplication>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpacerItem>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_MainWindow
{
public:
    QAction* actionOpen;
    QAction* actionOpenFolder;
    QAction* actionPaste;
    QAction* actionSave;
    QAction* actionSaveAs;
    QAction* actionExport;
    QAction* actionBatch;
    QAction* actionQuit;
    QAction* actionUndo;
    QAction* actionRedo;
    QAction* actionCopySettings;
    QAction* actionPasteSettings;
    QAction* actionReset;
    QAction* actionSettings;
    QAction* actionZoomIn;
    QAction* actionZoomOut;
    QAction* actionFit;
    QAction* actionActual;
    QAction* actionCompare;
    QAction* actionHistogram;
    QAction* actionFilmstrip;
    QAction* actionFullscreen;
    QAction* actionAbout;
    QAction* actionAboutQt;
    QAction* actionPrev;
    QAction* actionNext;
    QAction* actionWbPick;
    QAction* actionFaceDetect;
    QWidget* centralWidget;
    QVBoxLayout* rootLayout;
    QWidget* titleBar;
    QHBoxLayout* titleLayout;
    QLabel* logoLabel;
    QLabel* brandLabel;
    QLabel* brandSubLabel;
    QSpacerItem* brandSpacer;
    QToolButton* btnMenuFile;
    QToolButton* btnMenuEdit;
    QToolButton* btnMenuView;
    QToolButton* btnMenuFilter;
    QToolButton* btnMenuHelp;
    QSpacerItem* titleSpacer;
    QToolButton* btnMin;
    QToolButton* btnMax;
    QToolButton* btnClose;
    QWidget* contentWidget;
    QHBoxLayout* contentLayout;
    QWidget* leftPanel;
    QVBoxLayout* leftLayout;
    QLabel* leftHeader;
    QTabWidget* leftTabs;
    QWidget* tabQuick;
    QVBoxLayout* tabQuickLayout;
    QWidget* tabFilm;
    QVBoxLayout* tabFilmLayout;
    QWidget* tabTone;
    QVBoxLayout* tabToneLayout;
    QWidget* tabColor;
    QVBoxLayout* tabColorLayout;
    QWidget* tabDetail;
    QVBoxLayout* tabDetailLayout;
    QWidget* tabEffects;
    QVBoxLayout* tabEffectsLayout;
    QWidget* tabGeometry;
    QVBoxLayout* tabGeometryLayout;
    QWidget* tabCv;
    QVBoxLayout* tabCvLayout;
    QWidget* tabPresets;
    QVBoxLayout* tabPresetsLayout;
    QWidget* tabImport;
    QVBoxLayout* tabImportLayout;
    QWidget* centerPanel;
    QVBoxLayout* centerLayout;
    QWidget* viewerHost;
    QWidget* filmstripHost;
    QWidget* rightPanel;
    QVBoxLayout* rightLayout;
    QLabel* rightHeader;
    QWidget* histogramHost;
    QWidget* curveHost;
    QLabel* infoLabel;
    QWidget* rightActions;
    QHBoxLayout* rightActionsLayout;
    QPushButton* btnExportQuick;
    QPushButton* btnBatchQuick;
    QSpacerItem* rightSpacer;
    QWidget* bottomBar;
    QHBoxLayout* bottomLayout;
    QLabel* statusInfo;
    QSpacerItem* bottomSpacer;
    QLabel* statusBackend;
    QLabel* statusZoom;
    QLabel* statusRender;
    QMenuBar* menuBar;
    QMenu* menuFile;
    QMenu* menuEdit;
    QMenu* menuView;
    QMenu* menuHelp;

    void setupUi(QMainWindow* MainWindow)
    {
        if (MainWindow->objectName().isEmpty())
            MainWindow->setObjectName(QString::fromUtf8("MainWindow"));
        MainWindow->resize(1500, 920);
        QIcon icon;
        icon.addFile(QString::fromUtf8(":/icons/app.ico"), QSize(), QIcon::Normal, QIcon::Off);
        MainWindow->setWindowIcon(icon);
        actionOpen = new QAction(MainWindow);
        actionOpen->setObjectName(QString::fromUtf8("actionOpen"));
        actionOpenFolder = new QAction(MainWindow);
        actionOpenFolder->setObjectName(QString::fromUtf8("actionOpenFolder"));
        actionPaste = new QAction(MainWindow);
        actionPaste->setObjectName(QString::fromUtf8("actionPaste"));
        actionSave = new QAction(MainWindow);
        actionSave->setObjectName(QString::fromUtf8("actionSave"));
        actionSaveAs = new QAction(MainWindow);
        actionSaveAs->setObjectName(QString::fromUtf8("actionSaveAs"));
        actionExport = new QAction(MainWindow);
        actionExport->setObjectName(QString::fromUtf8("actionExport"));
        actionBatch = new QAction(MainWindow);
        actionBatch->setObjectName(QString::fromUtf8("actionBatch"));
        actionQuit = new QAction(MainWindow);
        actionQuit->setObjectName(QString::fromUtf8("actionQuit"));
        actionUndo = new QAction(MainWindow);
        actionUndo->setObjectName(QString::fromUtf8("actionUndo"));
        actionRedo = new QAction(MainWindow);
        actionRedo->setObjectName(QString::fromUtf8("actionRedo"));
        actionCopySettings = new QAction(MainWindow);
        actionCopySettings->setObjectName(QString::fromUtf8("actionCopySettings"));
        actionPasteSettings = new QAction(MainWindow);
        actionPasteSettings->setObjectName(QString::fromUtf8("actionPasteSettings"));
        actionReset = new QAction(MainWindow);
        actionReset->setObjectName(QString::fromUtf8("actionReset"));
        actionSettings = new QAction(MainWindow);
        actionSettings->setObjectName(QString::fromUtf8("actionSettings"));
        actionZoomIn = new QAction(MainWindow);
        actionZoomIn->setObjectName(QString::fromUtf8("actionZoomIn"));
        actionZoomOut = new QAction(MainWindow);
        actionZoomOut->setObjectName(QString::fromUtf8("actionZoomOut"));
        actionFit = new QAction(MainWindow);
        actionFit->setObjectName(QString::fromUtf8("actionFit"));
        actionActual = new QAction(MainWindow);
        actionActual->setObjectName(QString::fromUtf8("actionActual"));
        actionCompare = new QAction(MainWindow);
        actionCompare->setObjectName(QString::fromUtf8("actionCompare"));
        actionCompare->setCheckable(true);
        actionHistogram = new QAction(MainWindow);
        actionHistogram->setObjectName(QString::fromUtf8("actionHistogram"));
        actionHistogram->setCheckable(true);
        actionHistogram->setChecked(true);
        actionFilmstrip = new QAction(MainWindow);
        actionFilmstrip->setObjectName(QString::fromUtf8("actionFilmstrip"));
        actionFilmstrip->setCheckable(true);
        actionFilmstrip->setChecked(true);
        actionFullscreen = new QAction(MainWindow);
        actionFullscreen->setObjectName(QString::fromUtf8("actionFullscreen"));
        actionAbout = new QAction(MainWindow);
        actionAbout->setObjectName(QString::fromUtf8("actionAbout"));
        actionAboutQt = new QAction(MainWindow);
        actionAboutQt->setObjectName(QString::fromUtf8("actionAboutQt"));
        actionPrev = new QAction(MainWindow);
        actionPrev->setObjectName(QString::fromUtf8("actionPrev"));
        actionNext = new QAction(MainWindow);
        actionNext->setObjectName(QString::fromUtf8("actionNext"));
        actionWbPick = new QAction(MainWindow);
        actionWbPick->setObjectName(QString::fromUtf8("actionWbPick"));
        actionFaceDetect = new QAction(MainWindow);
        actionFaceDetect->setObjectName(QString::fromUtf8("actionFaceDetect"));
        centralWidget = new QWidget(MainWindow);
        centralWidget->setObjectName(QString::fromUtf8("centralWidget"));
        rootLayout = new QVBoxLayout(centralWidget);
        rootLayout->setSpacing(8);
        rootLayout->setObjectName(QString::fromUtf8("rootLayout"));
        rootLayout->setContentsMargins(10, 8, 10, 8);
        titleBar = new QWidget(centralWidget);
        titleBar->setObjectName(QString::fromUtf8("titleBar"));
        titleBar->setMinimumSize(QSize(0, 46));
        titleBar->setMaximumSize(QSize(16777215, 46));
        titleLayout = new QHBoxLayout(titleBar);
        titleLayout->setSpacing(8);
        titleLayout->setObjectName(QString::fromUtf8("titleLayout"));
        titleLayout->setContentsMargins(12, 4, 6, 4);
        logoLabel = new QLabel(titleBar);
        logoLabel->setObjectName(QString::fromUtf8("logoLabel"));
        logoLabel->setMinimumSize(QSize(32, 32));
        logoLabel->setMaximumSize(QSize(32, 32));
        logoLabel->setScaledContents(true);

        titleLayout->addWidget(logoLabel);

        brandLabel = new QLabel(titleBar);
        brandLabel->setObjectName(QString::fromUtf8("brandLabel"));
        brandLabel->setProperty("objectName", QVariant(QString::fromUtf8("brandTitle")));

        titleLayout->addWidget(brandLabel);

        brandSubLabel = new QLabel(titleBar);
        brandSubLabel->setObjectName(QString::fromUtf8("brandSubLabel"));
        brandSubLabel->setProperty("objectName", QVariant(QString::fromUtf8("brandSub")));

        titleLayout->addWidget(brandSubLabel);

        brandSpacer = new QSpacerItem(20, 20, QSizePolicy::Expanding, QSizePolicy::Minimum);

        titleLayout->addItem(brandSpacer);

        btnMenuFile = new QToolButton(titleBar);
        btnMenuFile->setObjectName(QString::fromUtf8("btnMenuFile"));
        btnMenuFile->setToolButtonStyle(Qt::ToolButtonTextOnly);

        titleLayout->addWidget(btnMenuFile);

        btnMenuEdit = new QToolButton(titleBar);
        btnMenuEdit->setObjectName(QString::fromUtf8("btnMenuEdit"));

        titleLayout->addWidget(btnMenuEdit);

        btnMenuView = new QToolButton(titleBar);
        btnMenuView->setObjectName(QString::fromUtf8("btnMenuView"));

        titleLayout->addWidget(btnMenuView);

        btnMenuFilter = new QToolButton(titleBar);
        btnMenuFilter->setObjectName(QString::fromUtf8("btnMenuFilter"));

        titleLayout->addWidget(btnMenuFilter);

        btnMenuHelp = new QToolButton(titleBar);
        btnMenuHelp->setObjectName(QString::fromUtf8("btnMenuHelp"));

        titleLayout->addWidget(btnMenuHelp);

        titleSpacer = new QSpacerItem(12, 20, QSizePolicy::Fixed, QSizePolicy::Minimum);

        titleLayout->addItem(titleSpacer);

        btnMin = new QToolButton(titleBar);
        btnMin->setObjectName(QString::fromUtf8("btnMin"));
        btnMin->setProperty("objectName", QVariant(QString::fromUtf8("windowButton")));

        titleLayout->addWidget(btnMin);

        btnMax = new QToolButton(titleBar);
        btnMax->setObjectName(QString::fromUtf8("btnMax"));
        btnMax->setProperty("objectName", QVariant(QString::fromUtf8("windowButton")));

        titleLayout->addWidget(btnMax);

        btnClose = new QToolButton(titleBar);
        btnClose->setObjectName(QString::fromUtf8("btnClose"));
        btnClose->setProperty("objectName", QVariant(QString::fromUtf8("closeButton")));

        titleLayout->addWidget(btnClose);


        rootLayout->addWidget(titleBar);

        contentWidget = new QWidget(centralWidget);
        contentWidget->setObjectName(QString::fromUtf8("contentWidget"));
        contentLayout = new QHBoxLayout(contentWidget);
        contentLayout->setSpacing(8);
        contentLayout->setObjectName(QString::fromUtf8("contentLayout"));
        contentLayout->setContentsMargins(0, 0, 0, 0);
        leftPanel = new QWidget(contentWidget);
        leftPanel->setObjectName(QString::fromUtf8("leftPanel"));
        leftPanel->setMinimumSize(QSize(300, 0));
        leftPanel->setMaximumSize(QSize(380, 16777215));
        leftLayout = new QVBoxLayout(leftPanel);
        leftLayout->setSpacing(8);
        leftLayout->setObjectName(QString::fromUtf8("leftLayout"));
        leftLayout->setContentsMargins(10, 10, 10, 10);
        leftHeader = new QLabel(leftPanel);
        leftHeader->setObjectName(QString::fromUtf8("leftHeader"));
        leftHeader->setProperty("objectName", QVariant(QString::fromUtf8("sectionTitle")));

        leftLayout->addWidget(leftHeader);

        leftTabs = new QTabWidget(leftPanel);
        leftTabs->setObjectName(QString::fromUtf8("leftTabs"));
        leftTabs->setDocumentMode(true);
        tabQuick = new QWidget();
        tabQuick->setObjectName(QString::fromUtf8("tabQuick"));
        tabQuickLayout = new QVBoxLayout(tabQuick);
        tabQuickLayout->setObjectName(QString::fromUtf8("tabQuickLayout"));
        tabQuickLayout->setContentsMargins(0, 0, 0, 0);
        leftTabs->addTab(tabQuick, QString());
        tabFilm = new QWidget();
        tabFilm->setObjectName(QString::fromUtf8("tabFilm"));
        tabFilmLayout = new QVBoxLayout(tabFilm);
        tabFilmLayout->setObjectName(QString::fromUtf8("tabFilmLayout"));
        leftTabs->addTab(tabFilm, QString());
        tabTone = new QWidget();
        tabTone->setObjectName(QString::fromUtf8("tabTone"));
        tabToneLayout = new QVBoxLayout(tabTone);
        tabToneLayout->setObjectName(QString::fromUtf8("tabToneLayout"));
        leftTabs->addTab(tabTone, QString());
        tabColor = new QWidget();
        tabColor->setObjectName(QString::fromUtf8("tabColor"));
        tabColorLayout = new QVBoxLayout(tabColor);
        tabColorLayout->setObjectName(QString::fromUtf8("tabColorLayout"));
        leftTabs->addTab(tabColor, QString());
        tabDetail = new QWidget();
        tabDetail->setObjectName(QString::fromUtf8("tabDetail"));
        tabDetailLayout = new QVBoxLayout(tabDetail);
        tabDetailLayout->setObjectName(QString::fromUtf8("tabDetailLayout"));
        leftTabs->addTab(tabDetail, QString());
        tabEffects = new QWidget();
        tabEffects->setObjectName(QString::fromUtf8("tabEffects"));
        tabEffectsLayout = new QVBoxLayout(tabEffects);
        tabEffectsLayout->setObjectName(QString::fromUtf8("tabEffectsLayout"));
        leftTabs->addTab(tabEffects, QString());
        tabGeometry = new QWidget();
        tabGeometry->setObjectName(QString::fromUtf8("tabGeometry"));
        tabGeometryLayout = new QVBoxLayout(tabGeometry);
        tabGeometryLayout->setObjectName(QString::fromUtf8("tabGeometryLayout"));
        leftTabs->addTab(tabGeometry, QString());
        tabCv = new QWidget();
        tabCv->setObjectName(QString::fromUtf8("tabCv"));
        tabCvLayout = new QVBoxLayout(tabCv);
        tabCvLayout->setObjectName(QString::fromUtf8("tabCvLayout"));
        leftTabs->addTab(tabCv, QString());
        tabPresets = new QWidget();
        tabPresets->setObjectName(QString::fromUtf8("tabPresets"));
        tabPresetsLayout = new QVBoxLayout(tabPresets);
        tabPresetsLayout->setObjectName(QString::fromUtf8("tabPresetsLayout"));
        leftTabs->addTab(tabPresets, QString());
        tabImport = new QWidget();
        tabImport->setObjectName(QString::fromUtf8("tabImport"));
        tabImportLayout = new QVBoxLayout(tabImport);
        tabImportLayout->setObjectName(QString::fromUtf8("tabImportLayout"));
        leftTabs->addTab(tabImport, QString());

        leftLayout->addWidget(leftTabs);


        contentLayout->addWidget(leftPanel);

        centerPanel = new QWidget(contentWidget);
        centerPanel->setObjectName(QString::fromUtf8("centerPanel"));
        centerLayout = new QVBoxLayout(centerPanel);
        centerLayout->setSpacing(6);
        centerLayout->setObjectName(QString::fromUtf8("centerLayout"));
        centerLayout->setContentsMargins(0, 0, 0, 0);
        viewerHost = new QWidget(centerPanel);
        viewerHost->setObjectName(QString::fromUtf8("viewerHost"));
        QSizePolicy sizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        sizePolicy.setHorizontalStretch(1);
        sizePolicy.setVerticalStretch(1);
        sizePolicy.setHeightForWidth(viewerHost->sizePolicy().hasHeightForWidth());
        viewerHost->setSizePolicy(sizePolicy);

        centerLayout->addWidget(viewerHost);

        filmstripHost = new QWidget(centerPanel);
        filmstripHost->setObjectName(QString::fromUtf8("filmstripHost"));
        filmstripHost->setMinimumSize(QSize(0, 100));
        filmstripHost->setMaximumSize(QSize(16777215, 104));

        centerLayout->addWidget(filmstripHost);


        contentLayout->addWidget(centerPanel);

        rightPanel = new QWidget(contentWidget);
        rightPanel->setObjectName(QString::fromUtf8("rightPanel"));
        rightPanel->setMinimumSize(QSize(310, 0));
        rightPanel->setMaximumSize(QSize(400, 16777215));
        rightLayout = new QVBoxLayout(rightPanel);
        rightLayout->setSpacing(8);
        rightLayout->setObjectName(QString::fromUtf8("rightLayout"));
        rightLayout->setContentsMargins(10, 10, 10, 10);
        rightHeader = new QLabel(rightPanel);
        rightHeader->setObjectName(QString::fromUtf8("rightHeader"));
        rightHeader->setProperty("objectName", QVariant(QString::fromUtf8("sectionTitle")));

        rightLayout->addWidget(rightHeader);

        histogramHost = new QWidget(rightPanel);
        histogramHost->setObjectName(QString::fromUtf8("histogramHost"));
        histogramHost->setMinimumSize(QSize(0, 120));
        histogramHost->setMaximumSize(QSize(16777215, 140));

        rightLayout->addWidget(histogramHost);

        curveHost = new QWidget(rightPanel);
        curveHost->setObjectName(QString::fromUtf8("curveHost"));
        curveHost->setMinimumSize(QSize(0, 230));

        rightLayout->addWidget(curveHost);

        infoLabel = new QLabel(rightPanel);
        infoLabel->setObjectName(QString::fromUtf8("infoLabel"));
        infoLabel->setAlignment(Qt::AlignLeading | Qt::AlignLeft | Qt::AlignTop);
        infoLabel->setWordWrap(true);
        infoLabel->setProperty("objectName", QVariant(QString::fromUtf8("hintLabel")));

        rightLayout->addWidget(infoLabel);

        rightActions = new QWidget(rightPanel);
        rightActions->setObjectName(QString::fromUtf8("rightActions"));
        rightActionsLayout = new QHBoxLayout(rightActions);
        rightActionsLayout->setSpacing(6);
        rightActionsLayout->setObjectName(QString::fromUtf8("rightActionsLayout"));
        btnExportQuick = new QPushButton(rightActions);
        btnExportQuick->setObjectName(QString::fromUtf8("btnExportQuick"));
        btnExportQuick->setProperty("objectName", QVariant(QString::fromUtf8("accentButton")));

        rightActionsLayout->addWidget(btnExportQuick);

        btnBatchQuick = new QPushButton(rightActions);
        btnBatchQuick->setObjectName(QString::fromUtf8("btnBatchQuick"));

        rightActionsLayout->addWidget(btnBatchQuick);


        rightLayout->addWidget(rightActions);

        rightSpacer = new QSpacerItem(20, 10, QSizePolicy::Minimum, QSizePolicy::Expanding);

        rightLayout->addItem(rightSpacer);


        contentLayout->addWidget(rightPanel);


        rootLayout->addWidget(contentWidget);

        bottomBar = new QWidget(centralWidget);
        bottomBar->setObjectName(QString::fromUtf8("bottomBar"));
        bottomBar->setMinimumSize(QSize(0, 34));
        bottomBar->setMaximumSize(QSize(16777215, 34));
        bottomLayout = new QHBoxLayout(bottomBar);
        bottomLayout->setSpacing(10);
        bottomLayout->setObjectName(QString::fromUtf8("bottomLayout"));
        bottomLayout->setContentsMargins(12, 2, 12, 2);
        statusInfo = new QLabel(bottomBar);
        statusInfo->setObjectName(QString::fromUtf8("statusInfo"));
        statusInfo->setProperty("objectName", QVariant(QString::fromUtf8("hintLabel")));

        bottomLayout->addWidget(statusInfo);

        bottomSpacer = new QSpacerItem(20, 20, QSizePolicy::Expanding, QSizePolicy::Minimum);

        bottomLayout->addItem(bottomSpacer);

        statusBackend = new QLabel(bottomBar);
        statusBackend->setObjectName(QString::fromUtf8("statusBackend"));
        statusBackend->setProperty("objectName", QVariant(QString::fromUtf8("valueLabel")));

        bottomLayout->addWidget(statusBackend);

        statusZoom = new QLabel(bottomBar);
        statusZoom->setObjectName(QString::fromUtf8("statusZoom"));
        statusZoom->setProperty("objectName", QVariant(QString::fromUtf8("valueLabel")));

        bottomLayout->addWidget(statusZoom);

        statusRender = new QLabel(bottomBar);
        statusRender->setObjectName(QString::fromUtf8("statusRender"));
        statusRender->setProperty("objectName", QVariant(QString::fromUtf8("valueLabel")));

        bottomLayout->addWidget(statusRender);


        rootLayout->addWidget(bottomBar);

        MainWindow->setCentralWidget(centralWidget);
        menuBar = new QMenuBar(MainWindow);
        menuBar->setObjectName(QString::fromUtf8("menuBar"));
        menuBar->setGeometry(QRect(0, 0, 1500, 0));
        menuBar->setVisible(false);
        menuFile = new QMenu(menuBar);
        menuFile->setObjectName(QString::fromUtf8("menuFile"));
        menuEdit = new QMenu(menuBar);
        menuEdit->setObjectName(QString::fromUtf8("menuEdit"));
        menuView = new QMenu(menuBar);
        menuView->setObjectName(QString::fromUtf8("menuView"));
        menuHelp = new QMenu(menuBar);
        menuHelp->setObjectName(QString::fromUtf8("menuHelp"));
        MainWindow->setMenuBar(menuBar);

        menuBar->addAction(menuFile->menuAction());
        menuBar->addAction(menuEdit->menuAction());
        menuBar->addAction(menuView->menuAction());
        menuBar->addAction(menuHelp->menuAction());
        menuFile->addAction(actionOpen);
        menuFile->addAction(actionOpenFolder);
        menuFile->addAction(actionPaste);
        menuFile->addSeparator();
        menuFile->addAction(actionSave);
        menuFile->addAction(actionSaveAs);
        menuFile->addAction(actionExport);
        menuFile->addAction(actionBatch);
        menuFile->addSeparator();
        menuFile->addAction(actionQuit);
        menuEdit->addAction(actionUndo);
        menuEdit->addAction(actionRedo);
        menuEdit->addSeparator();
        menuEdit->addAction(actionCopySettings);
        menuEdit->addAction(actionPasteSettings);
        menuEdit->addAction(actionReset);
        menuEdit->addSeparator();
        menuEdit->addAction(actionSettings);
        menuView->addAction(actionZoomIn);
        menuView->addAction(actionZoomOut);
        menuView->addAction(actionFit);
        menuView->addAction(actionActual);
        menuView->addSeparator();
        menuView->addAction(actionCompare);
        menuView->addAction(actionHistogram);
        menuView->addAction(actionFilmstrip);
        menuView->addSeparator();
        menuView->addAction(actionFullscreen);
        menuHelp->addAction(actionAbout);
        menuHelp->addAction(actionAboutQt);

        retranslateUi(MainWindow);

        leftTabs->setCurrentIndex(0);


        QMetaObject::connectSlotsByName(MainWindow);
    } // setupUi

    void retranslateUi(QMainWindow* MainWindow)
    {
        MainWindow->setWindowTitle(QCoreApplication::translate("MainWindow",
                                                               "\345\205\211\345\275\261\345\267\245\345\235\212 XuVision Studio",
                                                               nullptr));
        actionOpen->setText(QCoreApplication::translate("MainWindow",
                                                        "\346\211\223\345\274\200\345\233\276\347\211\207\342\200\246",
                                                        nullptr));
#if QT_CONFIG(shortcut)
        actionOpen->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+O", nullptr));
#endif // QT_CONFIG(shortcut)
        actionOpenFolder->setText(QCoreApplication::translate("MainWindow",
                                                              "\346\211\223\345\274\200\346\226\207\344\273\266\345\244\271\342\200\246",
                                                              nullptr));
        actionPaste->setText(QCoreApplication::translate("MainWindow",
                                                         "\344\273\216\345\211\252\350\264\264\346\235\277\347\262\230\350\264\264",
                                                         nullptr));
#if QT_CONFIG(shortcut)
        actionPaste->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+Shift+V", nullptr));
#endif // QT_CONFIG(shortcut)
        actionSave->setText(QCoreApplication::translate("MainWindow", "\344\277\235\345\255\230", nullptr));
#if QT_CONFIG(shortcut)
        actionSave->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+S", nullptr));
#endif // QT_CONFIG(shortcut)
        actionSaveAs->setText(
            QCoreApplication::translate("MainWindow", "\345\217\246\345\255\230\344\270\272\342\200\246", nullptr));
#if QT_CONFIG(shortcut)
        actionSaveAs->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+Shift+S", nullptr));
#endif // QT_CONFIG(shortcut)
        actionExport->setText(
            QCoreApplication::translate("MainWindow", "\345\257\274\345\207\272\342\200\246", nullptr));
#if QT_CONFIG(shortcut)
        actionExport->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+E", nullptr));
#endif // QT_CONFIG(shortcut)
        actionBatch->setText(
            QCoreApplication::translate("MainWindow", "\346\211\271\345\244\204\347\220\206\342\200\246", nullptr));
#if QT_CONFIG(shortcut)
        actionBatch->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+B", nullptr));
#endif // QT_CONFIG(shortcut)
        actionQuit->setText(QCoreApplication::translate("MainWindow", "\351\200\200\345\207\272", nullptr));
#if QT_CONFIG(shortcut)
        actionQuit->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+Q", nullptr));
#endif // QT_CONFIG(shortcut)
        actionUndo->setText(QCoreApplication::translate("MainWindow", "\346\222\244\351\224\200", nullptr));
#if QT_CONFIG(shortcut)
        actionUndo->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+Z", nullptr));
#endif // QT_CONFIG(shortcut)
        actionRedo->setText(QCoreApplication::translate("MainWindow", "\351\207\215\345\201\232", nullptr));
#if QT_CONFIG(shortcut)
        actionRedo->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+Y", nullptr));
#endif // QT_CONFIG(shortcut)
        actionCopySettings->setText(
            QCoreApplication::translate("MainWindow", "\345\244\215\345\210\266\350\256\276\347\275\256", nullptr));
#if QT_CONFIG(shortcut)
        actionCopySettings->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+Alt+C", nullptr));
#endif // QT_CONFIG(shortcut)
        actionPasteSettings->setText(
            QCoreApplication::translate("MainWindow", "\347\262\230\350\264\264\350\256\276\347\275\256", nullptr));
#if QT_CONFIG(shortcut)
        actionPasteSettings->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+Alt+V", nullptr));
#endif // QT_CONFIG(shortcut)
        actionReset->setText(QCoreApplication::translate("MainWindow",
                                                         "\351\207\215\347\275\256\345\205\250\351\203\250\350\260\203\346\225\264",
                                                         nullptr));
#if QT_CONFIG(shortcut)
        actionReset->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+Shift+R", nullptr));
#endif // QT_CONFIG(shortcut)
        actionSettings->setText(
            QCoreApplication::translate("MainWindow", "\351\246\226\351\200\211\351\241\271\342\200\246", nullptr));
#if QT_CONFIG(shortcut)
        actionSettings->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+,", nullptr));
#endif // QT_CONFIG(shortcut)
        actionZoomIn->setText(QCoreApplication::translate("MainWindow", "\346\224\276\345\244\247", nullptr));
#if QT_CONFIG(shortcut)
        actionZoomIn->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl++", nullptr));
#endif // QT_CONFIG(shortcut)
        actionZoomOut->setText(QCoreApplication::translate("MainWindow", "\347\274\251\345\260\217", nullptr));
#if QT_CONFIG(shortcut)
        actionZoomOut->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+-", nullptr));
#endif // QT_CONFIG(shortcut)
        actionFit->setText(QCoreApplication::translate("MainWindow", "\351\200\202\345\272\224\347\252\227\345\217\243",
                                                       nullptr));
#if QT_CONFIG(shortcut)
        actionFit->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+0", nullptr));
#endif // QT_CONFIG(shortcut)
        actionActual->setText(
            QCoreApplication::translate("MainWindow", "\345\256\236\351\231\205\345\244\247\345\260\217", nullptr));
#if QT_CONFIG(shortcut)
        actionActual->setShortcut(QCoreApplication::translate("MainWindow", "Ctrl+1", nullptr));
#endif // QT_CONFIG(shortcut)
        actionCompare->setText(
            QCoreApplication::translate("MainWindow", "\345\211\215\345\220\216\345\257\271\346\257\224", nullptr));
#if QT_CONFIG(shortcut)
        actionCompare->setShortcut(QCoreApplication::translate("MainWindow", "Backslash", nullptr));
#endif // QT_CONFIG(shortcut)
        actionHistogram->setText(QCoreApplication::translate("MainWindow",
                                                             "\346\230\276\347\244\272\347\233\264\346\226\271\345\233\276",
                                                             nullptr));
        actionFilmstrip->setText(QCoreApplication::translate("MainWindow",
                                                             "\346\230\276\347\244\272\350\203\266\347\211\207\346\235\241",
                                                             nullptr));
        actionFullscreen->setText(QCoreApplication::translate("MainWindow", "\345\205\250\345\261\217", nullptr));
#if QT_CONFIG(shortcut)
        actionFullscreen->setShortcut(QCoreApplication::translate("MainWindow", "F11", nullptr));
#endif // QT_CONFIG(shortcut)
        actionAbout->setText(QCoreApplication::translate("MainWindow",
                                                         "\345\205\263\344\272\216 \345\205\211\345\275\261\345\267\245\345\235\212\342\200\246",
                                                         nullptr));
        actionAboutQt->setText(
            QCoreApplication::translate("MainWindow", "\345\205\263\344\272\216 Qt\342\200\246", nullptr));
        actionPrev->setText(QCoreApplication::translate("MainWindow", "\344\270\212\344\270\200\345\274\240", nullptr));
#if QT_CONFIG(shortcut)
        actionPrev->setShortcut(QCoreApplication::translate("MainWindow", "Left", nullptr));
#endif // QT_CONFIG(shortcut)
        actionNext->setText(QCoreApplication::translate("MainWindow", "\344\270\213\344\270\200\345\274\240", nullptr));
#if QT_CONFIG(shortcut)
        actionNext->setShortcut(QCoreApplication::translate("MainWindow", "Right", nullptr));
#endif // QT_CONFIG(shortcut)
        actionWbPick->setText(QCoreApplication::translate("MainWindow",
                                                          "\347\231\275\345\271\263\350\241\241\345\220\270\347\256\241",
                                                          nullptr));
#if QT_CONFIG(shortcut)
        actionWbPick->setShortcut(QCoreApplication::translate("MainWindow", "W", nullptr));
#endif // QT_CONFIG(shortcut)
        actionFaceDetect->setText(
            QCoreApplication::translate("MainWindow", "\344\272\272\350\204\270\345\256\232\344\275\215", nullptr));
#if QT_CONFIG(shortcut)
        actionFaceDetect->setShortcut(QCoreApplication::translate("MainWindow", "F", nullptr));
#endif // QT_CONFIG(shortcut)
        brandLabel->setText(
            QCoreApplication::translate("MainWindow", "\345\205\211\345\275\261\345\267\245\345\235\212", nullptr));
        brandSubLabel->setText(QCoreApplication::translate("MainWindow",
                                                           "XuVision Studio \302\267 \350\203\266\347\211\207\344\270\216\346\225\260\345\255\227\346\232\227\346\210\277",
                                                           nullptr));
        btnMenuFile->setText(QCoreApplication::translate("MainWindow", "\346\226\207\344\273\266", nullptr));
        btnMenuEdit->setText(QCoreApplication::translate("MainWindow", "\347\274\226\350\276\221", nullptr));
        btnMenuView->setText(QCoreApplication::translate("MainWindow", "\350\247\206\345\233\276", nullptr));
        btnMenuFilter->setText(QCoreApplication::translate("MainWindow", "\346\273\244\351\225\234", nullptr));
        btnMenuHelp->setText(QCoreApplication::translate("MainWindow", "\345\270\256\345\212\251", nullptr));
        btnMin->setText(QCoreApplication::translate("MainWindow", "\342\200\224", nullptr));
        btnMax->setText(QCoreApplication::translate("MainWindow", "\342\226\241", nullptr));
        btnClose->setText(QCoreApplication::translate("MainWindow", "\342\234\225", nullptr));
        leftHeader->setText(QCoreApplication::translate("MainWindow",
                                                        "\346\232\227\346\210\277\345\267\245\344\275\234\345\217\260",
                                                        nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabQuick),
                             QCoreApplication::translate("MainWindow", "\345\277\253\351\200\237", nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabFilm),
                             QCoreApplication::translate("MainWindow", "\350\203\266\347\211\207", nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabTone),
                             QCoreApplication::translate("MainWindow", "\346\230\216\346\232\227", nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabColor),
                             QCoreApplication::translate("MainWindow", "\351\242\234\350\211\262", nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabDetail),
                             QCoreApplication::translate("MainWindow", "\347\273\206\350\212\202", nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabEffects),
                             QCoreApplication::translate("MainWindow", "\347\211\271\346\225\210", nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabGeometry),
                             QCoreApplication::translate("MainWindow", "\345\207\240\344\275\225", nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabCv),
                             QCoreApplication::translate("MainWindow", "\350\247\206\350\247\211", nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabPresets),
                             QCoreApplication::translate("MainWindow", "\351\242\204\350\256\276", nullptr));
        leftTabs->setTabText(leftTabs->indexOf(tabImport),
                             QCoreApplication::translate("MainWindow", "\345\257\274\345\205\245", nullptr));
        rightHeader->setText(QCoreApplication::translate("MainWindow",
                                                         "\345\275\261\350\260\203\344\270\216\346\233\262\347\272\277",
                                                         nullptr));
        infoLabel->setText(QCoreApplication::translate("MainWindow",
                                                       "\347\255\211\345\276\205\350\275\275\345\205\245\347\205\247\347\211\207\342\200\246",
                                                       nullptr));
        btnExportQuick->setText(
            QCoreApplication::translate("MainWindow", "\345\257\274\345\207\272\346\210\220\347\211\207", nullptr));
        btnBatchQuick->setText(
            QCoreApplication::translate("MainWindow", "\346\211\271\345\244\204\347\220\206", nullptr));
        statusInfo->setText(QCoreApplication::translate("MainWindow", "\345\260\261\347\273\252", nullptr));
        statusBackend->setText(
            QCoreApplication::translate("MainWindow", "SIMD \302\267 \345\244\232\346\240\270", nullptr));
        statusZoom->setText(QCoreApplication::translate("MainWindow", "\351\200\202\345\272\224", nullptr));
        statusRender->setText(QCoreApplication::translate("MainWindow", "\342\200\224 ms", nullptr));
        menuFile->setTitle(QCoreApplication::translate("MainWindow", "\346\226\207\344\273\266", nullptr));
        menuEdit->setTitle(QCoreApplication::translate("MainWindow", "\347\274\226\350\276\221", nullptr));
        menuView->setTitle(QCoreApplication::translate("MainWindow", "\350\247\206\345\233\276", nullptr));
        menuHelp->setTitle(QCoreApplication::translate("MainWindow", "\345\270\256\345\212\251", nullptr));
    } // retranslateUi
};

namespace Ui
{
    class MainWindow : public Ui_MainWindow
    {
    };
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_MAINWINDOW_H
