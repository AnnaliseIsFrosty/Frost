#include "Application.h"
#include <SDL3/SDL.h>


namespace Frost {

	Application::Application() {
		mWindow = std::unique_ptr<Window>(Window::Create());
		mWindow->SetEventCallback([this](Event& e) {OnEvent(e); });
		
		//HWND wind = (HWND)m_Window->GetWindow();
		mRenderer = std::unique_ptr<Renderer>(Renderer::Create(mWindow->GetWindow(), mTimer.get()));

		mInputHandler = std::make_unique<Input>(Input::Create());

		mTimer = std::make_unique<Timer>();

	}

	Application::~Application() {

	}

	void Application::Run() {
		while (mRunning)
		{
			mTimer->CalculateDeltaTime();
			//if (Input::IsKeyPressed(FrostKeycode::SPACE))
			//{
			//	std::cout << "FROSTY SPACE YAYA!" << std::endl;
			//}

			mWindow->OnUpdate();
			mRenderer->Render(mTimer->GetTime());
		
		
			mApp->Run();

		}
	
	}

	void Application::OnEvent(Event& e)
	{
		//std::cout << "Frosty Event Called! Hee-Ho!" << std::endl;
		EventDispatcher dispatcher(e);
		dispatcher.Dispatch<WindowCloseEvent>([this](WindowCloseEvent& ev) { return OnWindowClose(ev); });
		dispatcher.Dispatch<WindowResizeEvent>([this](WindowResizeEvent& ev) { return OnWindowResize(ev); });
	}

	bool Application::OnWindowClose(WindowCloseEvent& e)
	{
		mRunning = false;
		return true;
	}

	bool Application::OnWindowResize(WindowResizeEvent& e)
	{
		std::cout << "RESIZED WINDOW HEE HO!" << std::endl;
		mRenderer->OnResize(e.GetWidth(), e.GetHeight());
		return true;
	}
}