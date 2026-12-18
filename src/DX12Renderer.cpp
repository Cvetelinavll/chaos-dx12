#include <Windows.h>
#include <QApplication>
#include "MyApp.h"

extern "C" { __declspec(dllexport) extern const UINT D3D12SDKVersion = 621; }
extern "C" { __declspec(dllexport) extern const char* D3D12SDKPath = ".\\D3D12\\"; }

int main(int argc, char* argv[])
{
    QApplication qtApp(argc, argv);
    MyApp app;

	if (false==app.init())
	{
		return 1;
	}
	return qtApp.exec();
}