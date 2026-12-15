#ifndef KONGDESKTOP_WIDGET_COLOR_PICKER_H
#define KONGDESKTOP_WIDGET_COLOR_PICKER_H

#include <Windows.h>

struct KongdesktopWidgetColor
{
	BYTE red;
	BYTE green;
	BYTE blue;
	BYTE alpha;
};

class KongdesktopWidgetColorPicker
{
public:
	// The first swatch shows defaultColor, normally the setting's default.
	static bool Show(HWND owner, KongdesktopWidgetColor& color, COLORREF defaultColor = RGB(44, 44, 46));
};

#endif
