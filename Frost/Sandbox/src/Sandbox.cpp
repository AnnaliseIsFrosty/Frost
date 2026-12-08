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
			movementVec.z += 1.f;
		}
		if (mInputHandler->IsKeyPressed(Frost::FrostKeycode::S))
		{
			movementVec.z -= 1.f;
		}
		if (mInputHandler->IsKeyPressed(Frost::FrostKeycode::A))
		{
			movementVec.x -= 1.f;
		}
		if (mInputHandler->IsKeyPressed(Frost::FrostKeycode::D))
		{
			movementVec.x += 1.f;
		}
		
		DirectX::XMVector3Normalize(movementVec);
		movementVec *= mCamera->GetSpeed() * mTimer->GetDeltaTime();
		mCamera->SetPos(mCamera->GetPos() + movementVec);
		mCamera->SetFocalPoint(mCamera->GetPos() + mCamera->GetLookingAt());


		//DirectX::XMStoreFloat3(&movementVec, DirectX::XMVector3Normalize(XMLoadFloat3(&movementVec)));
		//
		//movementVec = XMVectorMultiply(XMLoadFloat3(&movementVec), XMLoadFloat(&(float)(mTimer->GetDeltaTime())));
		//mCamera->SetPos(VEC3ADD(mCamera->GetPos(), (movementVec * mTimer->GetDeltaTime() * mCamera->GetSpeed())));
		//mCamera->SetFocalPoint(VEC3ADD(mCamera->GetPos(), mCamera->GetLookingAt()));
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