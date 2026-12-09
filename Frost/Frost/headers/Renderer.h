#pragma once
#include "Timer.h"
#include "FrostIncludes.h"
#include "Camera.h"
#include "BasePrimitive.h"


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

		virtual void SetSceneItems(std::unordered_map<std::string, std::shared_ptr<BasePrimitive>> sceneItemsVal) { mSceneItems = sceneItemsVal; };

	protected:
		Camera* mCam = nullptr;
		std::unordered_map<std::string, std::shared_ptr<BasePrimitive>> mSceneItems;

	private:



	};


}