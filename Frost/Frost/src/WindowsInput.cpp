#include "WindowsInput.h"
#include <SDL3/SDL.h>
#include "FrostIncludes.h"

namespace Frost
{
	Input* Input::Create()
	{
		assert(!instantiated); // An insance of Input already exists, please use that!
		instantiated = true;
		return new WindowsInput();
	}

	bool WindowsInput::IsKeyPressed(FrostKeycode keycode)
	{
		const bool* keyboardState = SDL_GetKeyboardState(NULL);
		if (keyboardState[SDL_GetScancodeFromKey((int)keycode, NULL)])
		{
			std::cout << "Key pressed!" << std::endl;
			return true;
		}
		else {
			return false;
		}
	}

	bool WindowsInput::IsMouseButtonPressed(FrostMouseButton button)
	{
		//float x;
		//float y;
		//std::cout << (int)button << std::endl;
		SDL_MouseButtonFlags mouseState = SDL_GetMouseState(NULL, NULL);
		std::cout << (int)mouseState << std::endl;
		return (int)mouseState == (int)button;
	}

	float WindowsInput::GetMouseX()
	{
		float x;
		SDL_MouseButtonFlags mouseState = SDL_GetMouseState(&x, NULL);
		return x;
	}

	float WindowsInput::GetMouseY()
	{
		float y;
		SDL_MouseButtonFlags mouseState = SDL_GetMouseState(NULL, &y);
		return y;
	}

}