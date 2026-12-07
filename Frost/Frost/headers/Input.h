#pragma once
#include "KeyCodes.h"


namespace Frost
{
	class Input
	{
	public:
		virtual ~Input() {};

		virtual bool IsKeyPressed(FrostKeycode keycode) = 0;
		virtual bool IsMouseButtonPressed(FrostMouseButton button) = 0;
		virtual float GetMouseX() = 0;
		virtual float GetMouseY() = 0;

		static Input* Create();

	protected:
		inline static bool instantiated = false;
	//	virtual bool IsKeyPressedImpl(FrostKeycode keycode) = 0;
	//	virtual bool IsMouseButtonPressedImpl(FrostMouseButton button) = 0;
	//	virtual float GetMouseXImpl() = 0;
	//	virtual float GetMouseYImpl() = 0;
	};

}