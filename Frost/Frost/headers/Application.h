#pragma once
#include "FrostIncludes.h"
#include "Window.h"
#include "Events/Event.h"
#include "Events/ApplicationEvent.h"
#include "Input.h"
#include "Renderer.h"
#include "Timer.h"
#include "Camera.h"
#include "BasePrimitive.h"

namespace Frost {
	class Application {
	public: 
		Application();
		virtual ~Application();

		void SetApp(Application* app) { mApp = app; };

		virtual void Run();

		void OnEvent(Event& event);

	protected:
		Application* mApp;
		std::unique_ptr<Timer> mTimer;
		std::unique_ptr<Window> mWindow;
		std::unique_ptr<Renderer> mRenderer;
		std::unique_ptr<Input> mInputHandler;

		std::unordered_map<std::string, std::shared_ptr<BasePrimitive>> mSceneItems;

	private:
		bool OnWindowClose(WindowCloseEvent& e);
		bool OnWindowResize(WindowResizeEvent& e);

		bool mRunning = true;
	};

	// To be defined in client
	Application* CreateApplication();
}