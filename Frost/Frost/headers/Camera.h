#pragma once
#include "FrostIncludes.h"

namespace Frost
{

	class Camera
	{
	public:
		Camera(DirectX::XMFLOAT3 posVal) {
			SetPos(posVal);
			SetFocalPoint(DirectX::XMFLOAT3(posVal.x, posVal.y, posVal.z + 1.f));
			SetLookingAt(DirectX::XMFLOAT3(0.f, 0.f, 1.f));
		};
		~Camera() = default;
		

		DirectX::XMFLOAT3 GetPos() { return mPos; };
		void SetPos(DirectX::XMFLOAT3 posVal) { mPos = posVal; };
		
		DirectX::XMFLOAT3 GetFocalPoint() { return mFocalPoint; }; 
		void SetFocalPoint(DirectX::XMFLOAT3 fpVal) { mFocalPoint = fpVal; };

		DirectX::XMFLOAT3 GetLookingAt() { return mLookingAt; }; 
		void SetLookingAt(DirectX::XMFLOAT3 lookAtVal) { mLookingAt = lookAtVal; };

		float GetSpeed() { return mSpeed; };
		void SetSpeed(float val) { mSpeed = val; };

	protected:
		float mSpeed = 2.f;
		DirectX::XMFLOAT3 mPos;
		DirectX::XMFLOAT3 mFocalPoint;
		DirectX::XMFLOAT3 mLookingAt;


	private:

	};

}