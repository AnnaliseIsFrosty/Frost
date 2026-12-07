#pragma once
#include "Input.h"
#include "KeyCodes.h"

namespace Frost
{
	class WindowsInput : public Input
	{
	public:
		WindowsInput() {};
		virtual ~WindowsInput() {};

		virtual bool IsKeyPressed(FrostKeycode keycode) override;

		virtual bool IsMouseButtonPressed(FrostMouseButton button) override;
		virtual float GetMouseX() override;
		virtual float GetMouseY() override;
	};
}