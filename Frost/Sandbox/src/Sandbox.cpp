#include <Frost.h>
#include <../headers/Input.h>

using namespace DirectX;

class Sandbox : public Frost::Application
{
public : 
	Sandbox()
	{
		mCamera = std::make_unique<Frost::Camera>(DirectX::XMFLOAT3(0.f, 3.5f, -7.f));
		mRenderer->SetCamera(mCamera.get());

	}
	~Sandbox()
	{

	}

	void CameraMovement()
	{
		float3 movementVec;
		if (mInputHandler->IsKeyPressed(Frost::FrostKeycode::W))
		{
			VEC3ADD(movementVec, float3(0.f, 0.f, 1.f));
		}
		if (mInputHandler->IsKeyPressed(Frost::FrostKeycode::S))
		{
			VEC3ADD(movementVec, float3(0.f, 0.f, -1.f));
		}
		if (mInputHandler->IsKeyPressed(Frost::FrostKeycode::A))
		{
			VEC3ADD(movementVec, float3(-1.f, 0.f, 0.f));
		}
		if (mInputHandler->IsKeyPressed(Frost::FrostKeycode::D))
		{
			VEC3ADD(movementVec, float3(1.f, 0.f, 0.f));
		}
		
		DirectX::XMStoreFloat3(&movementVec, DirectX::XMVector3Normalize(XMLoadFloat3(&movementVec)));
		
		//movementVec = XMVectorMultiply(XMLoadFloat3(&movementVec), XMLoadFloat(&(float)(mTimer->GetDeltaTime())));
		mCamera->SetPos(VEC3ADD(mCamera->GetPos(), (movementVec * mTimer->GetDeltaTime() * mCamera->GetSpeed())));
		mCamera->SetFocalPoint(VEC3ADD(mCamera->GetPos(), mCamera->GetLookingAt()));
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