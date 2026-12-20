#pragma once
#include "QObject.h"
#include "Renderer.h"

class MainWindow;
class QTimer;

class MyApp:public QObject
{
	Q_OBJECT
public:
	bool init();
public slots:
	void onIdleTick();
	void onCameraPan(int deltaX, int deltaY);
	void onQuit();
	void onToggleRenderMode();
private:
	bool initWindow();
	void renderFrame();
	void updateRenderStats();

private:
	Renderer renderer;
	FrameData frameData;
	MainWindow* mainWnd;
	QTimer* idleTimer;
	QTimer* fpsTimer;
	int frameIdxAtLastFPSCalc = 0;
};