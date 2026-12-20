#include "MainWindow.h"
#include "MyApp.h"
#include <QCloseEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>

MainWindow::MainWindow(MyApp* app,  int viewportWidth, int viewportHeight, QWidget* parent)
    : QMainWindow(parent), app(app)
{
    setWindowTitle("DX12Renderer");

    QWidget* centralWidget = new QWidget(this);
    mainLayout = new QGridLayout(centralWidget);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    viewport = new ViewportWidget(centralWidget);
    viewport->setFixedSize(viewportWidth, viewportHeight);
    connect(viewport, &ViewportWidget::cameraPan, app, &MyApp::onCameraPan);

    statusBar = new QWidget(centralWidget);
    QHBoxLayout* statusLayout = new QHBoxLayout(statusBar);
    statusLayout->setContentsMargins(4, 2, 4, 2);
    renderModeButton = new QPushButton(statusBar);
    statusLayout->addWidget(renderModeButton);
    connect(renderModeButton, &QPushButton::clicked, app, &MyApp::onToggleRenderMode);
    statusLayout->addStretch();
    statusLayout->addWidget(new QLabel("FPS:", statusBar));
    statusFPS = new QLabel("0", statusBar);
    statusLayout->addWidget(statusFPS);

    mainLayout->addWidget(viewport, 0, 0);
    mainLayout->addWidget(statusBar, 1, 0);

    setCentralWidget(centralWidget);
}

void MainWindow::setFPS(const int fps)
{
    statusFPS->setText(QString::number(fps));
}

HWND MainWindow::getViewportHandle() const
{
    return viewport->getNativeWindowHandle();
}

void MainWindow::closeEvent(QCloseEvent * event)
{
    app->onQuit();
    QMainWindow::closeEvent(event);
}

void MainWindow::setRenderModeText(const bool rayTracing)
{
    renderModeButton->setText(rayTracing ? "Ray tracing (click for rasterization)" : "Rasterization (click for ray tracing)");
}
