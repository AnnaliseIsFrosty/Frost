#include <Frost.h>

using namespace DirectX;

class Sandbox : public Frost::Application
{
public : 
	Sandbox()
	{
		mCamera = std::make_unique<Frost::Camera>(Vector3(0, 0, 0));
		mRenderer->SetCamera(mCamera.get());

		mSceneItems["box"] = std::make_shared<Frost::CubePrimitive>(Vector3(0.f, 5.f, 0.f), Vector3(3.f, 2.f, 2.5f));

		mRenderer->SetSceneItems(mSceneItems);
	}
	~Sandbox()
	{

	}

	void CameraMovement()
	{
		Vector2 mousePosDiff(Vector2(mInputHandler->GetMouseX(), mInputHandler->GetMouseY()) - mLastMousePos);
		float dx = XMConvertToRadians(0.25f * mousePosDiff.x);
		float dy = XMConvertToRadians(0.25f * mousePosDiff.y);

		if (mInputHandler->IsMouseButtonPressed(Frost::FrostMouseButton::BUTTON_RIGHT))
		{
			mCamera->Pitch(dy);
			mCamera->RotateY(dx);
		}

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

		mLastMousePos = Vector2(mInputHandler->GetMouseX(), mInputHandler->GetMouseY());
	}

	virtual void Run() override
	{
		CameraMovement();
	}

private:
	std::unique_ptr<Frost::Camera> mCamera;
	Vector2 mLastMousePos;
};


Frost::Application* Frost::CreateApplication() {
	return new Sandbox();
}