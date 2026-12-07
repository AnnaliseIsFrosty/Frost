#include <Frost.h>
#include <../headers/Input.h>

class Sandbox : public Frost::Application
{
public : 
	Sandbox()
	{
		mCamera = std::make_unique<Frost::Camera>(0.f, 3.5f, -7.f);
		mRenderer->SetCamera(mCamera.get());
	}
	~Sandbox()
	{

	}

	virtual void Run() override
	{
		//std::cout << "App running" << std::endl;
		//std::cout << Frost::Input::GetMouseX() << std::endl;
		//std::cout << timer.GetTime() << std::endl;

		mCamera->SetPos(mCamera->GetPosX(), mCamera->GetPosY() + mTimer->GetDeltaTime(), mCamera->GetPosZ());
	}

private:
	std::unique_ptr<Frost::Camera> mCamera;
};


Frost::Application* Frost::CreateApplication() {
	return new Sandbox();
}