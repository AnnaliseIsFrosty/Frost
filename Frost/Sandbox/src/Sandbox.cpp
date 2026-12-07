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

	void CameraMovement()
	{
		if (mInputHandler->IsKeyPressed(Frost::FrostKeycode::W))
		{

		}


		mCamera->SetFocalPoint(mCamera->GetPosX() + mCamera->GetLookingAtX(),
							   mCamera->GetPosY() + mCamera->GetLookingAtY(), 
							   mCamera->GetPosZ() + mCamera->GetLookingAtZ());
	}

	virtual void Run() override
	{
		//std::cout << "App running" << std::endl;
		//std::cout << Frost::Input::GetMouseX() << std::endl;
		//std::cout << timer.GetTime() << std::endl;

		if (mInputHandler->IsMouseButtonPressed(Frost::FrostMouseButton::BUTTON_LEFT))
		{
			//mCamera->SetPos(mCamera->GetPosX(), mCamera->GetPosY() + mTimer->GetDeltaTime(), mCamera->GetPosZ());
			//mCamera->SetFocalPoint(mCamera->GetPosX(), mCamera->GetPosY(), mCamera->GetPosZ() + 5.f);
		}
		//if (mInputHandler->IsMouseButtonPressed(Frost::FrostMouseButton::BUTTON_RIGHT))
		//{
		//	std::cout << "muose button right" << std::endl;
		//	//mCamera->SetPos(mCamera->GetPosX(), mCamera->GetPosY() + mTimer->GetDeltaTime(), mCamera->GetPosZ());
		//	//mCamera->SetFocalPoint(mCamera->GetPosX(), mCamera->GetPosY(), mCamera->GetPosZ() + 5.f);
		//}
	}

private:
	std::unique_ptr<Frost::Camera> mCamera;
};


Frost::Application* Frost::CreateApplication() {
	return new Sandbox();
}