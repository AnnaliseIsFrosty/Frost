#pragma once
#include "Timer.h"
#include "FrostIncludes.h"
#include "Camera.h"


namespace Frost
{
	class Renderer
	{
	public:
		virtual ~Renderer() {};

		static Renderer* Create(void* windowHandle, Timer* timer);

		virtual void Init() = 0;
		virtual void Render(double time) = 0;
		virtual void OnResize(float width, float height) = 0;
		virtual void SetCamera(Camera* cam) { mCam = cam; }

	protected:
		Camera* mCam = nullptr;

	private:



	};


}