#include "MyApp.h"
#include "MainWindow.h"
#include <QTimer>

bool MyApp::init()
{
	if (false==initWindow())
	{
		return false;
	}
	mainWnd->show();

	renderer.prepareForRendering(mainWnd->getViewportHandle());
	mainWnd->setWindowTitle(QString("DX12Renderer - %1").arg(QString::fromStdWString(renderer.getAdapterName())));

	mainWnd->setRenderModeText(renderer.isRayTracing());

	idleTimer = new QTimer(mainWnd);
	connect(idleTimer, &QTimer::timeout, this, &MyApp::onIdleTick);
	idleTimer->start(0);

	fpsTimer = new QTimer(mainWnd);
	connect(fpsTimer,&QTimer::timeout, this, &MyApp::updateRenderStats);
	fpsTimer->start(1000);

	return true;
}

bool MyApp::initWindow()
{
	mainWnd = new MainWindow(this, renderer.getWidth(), renderer.getHeight());
	return true;
}

void MyApp::onQuit()
{
	idleTimer->stop();
	fpsTimer->stop();
	renderer.stopRendering();
}

void MyApp::onToggleRenderMode()
{
	renderer.toggleRenderMode();
	mainWnd->setRenderModeText(renderer.isRayTracing());
}

void MyApp::onIdleTick()
{
	renderFrame();
}

void MyApp::onCameraPan(int deltaX, int deltaY)
{
	frameData.offsetX += 2.f * deltaX / renderer.getWidth();
	frameData.offsetY -= 2.f * deltaY / renderer.getHeight();
}

void MyApp::renderFrame()
{
	renderer.renderFrameWithSwapChain(frameData);
}

void MyApp::updateRenderStats()
{
	const UINT64 frameIdx = renderer.getFrameIdx();
	mainWnd->setFPS(static_cast<int>(frameIdx - frameIdxAtLastFPSCalc));
	frameIdxAtLastFPSCalc = frameIdx;
}