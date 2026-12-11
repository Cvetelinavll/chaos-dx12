#pragma once
#include <Windows.h>
#include <QWidget>
#include <QMouseEvent>
#include <QPoint>

class ViewportWidget:public QWidget
{
	Q_OBJECT
public:
	explicit ViewportWidget(QWidget* parent = nullptr) :QWidget(parent) {}

	HWND getNativeWindowHandle() 
	{
		return reinterpret_cast<HWND>(winId());
	}
signals:
	void cameraPan(int deltaX, int deltaY);

protected:
	void mousePressEvent(QMouseEvent* event) override
	{
		if (event->button() == Qt::LeftButton)
		{
			lastMousePos = event->position().toPoint();
		}
	}

	void mouseMoveEvent(QMouseEvent* event) override
	{
		if (event->buttons() & Qt::LeftButton)
		{
			const QPoint mousePos = event->position().toPoint();
			emit cameraPan(mousePos.x() - lastMousePos.x(), mousePos.y() - lastMousePos.y());
			lastMousePos = mousePos;
		}
	}

private:
	QPoint lastMousePos;
};