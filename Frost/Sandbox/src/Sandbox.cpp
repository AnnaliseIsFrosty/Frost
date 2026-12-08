#include <Frost.h>
#include <../headers/Input.h>

using namespace DirectX;

class Sandbox : public Frost::Application
{
public : 
	Sandbox()
	{
		mCamera = std::make_unique<Frost::Camera>(Vector3(0, 0, 0));
		mRenderer->SetCamera(mCamera.get());

	}
	~Sandbox()
	{

	}

	void CameraMovement()
	{
		Vector3 movementVec = Vector3(0, 0, 0);
		if (mInputHandler->IsKeyPressed(Frost::FrostKeycode::W))
		{
			movementVec += mCamera->GetForwardVector();
		}
		if (mInputHandler->IsKeyPressed(Frost::FrostKeycode::S))
		{
			movementVec -= mCamera->GetForwardVector();
		}
		if (mInputHandler->IsKeyPressed(Frost::FrostKeycode::A))
		{
			movementVec -= mCamera->GetRightVector();
		}
		if (mInputHandler->IsKeyPressed(Frost::FrostKeycode::D))
		{
			movementVec += mCamera->GetRightVector();
		}
		if (mInputHandler->IsKeyPressed(Frost::FrostKeycode::Q))
		{
			movementVec -= mCamera->GetUpVector();
		}
		if (mInputHandler->IsKeyPressed(Frost::FrostKeycode::E))
		{
			movementVec += mCamera->GetUpVector();
		}
		
		DirectX::XMVector3Normalize(movementVec);
		movementVec *= mCamera->GetSpeed() * mTimer->GetDeltaTime();
		mCamera->SetPos(mCamera->GetPos() + movementVec);
		mCamera->SetFocalPoint(mCamera->GetPos() + mCamera->GetForwardVector());
	}

	virtual void Run() override
	{
		CameraMovement();
	}

private:
	std::unique_ptr<Frost::Camera> mCamera;
};


Frost::Application* Frost::CreateApplication() {
	return new Sandbox();
}