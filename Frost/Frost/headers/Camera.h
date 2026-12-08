#pragma once
#include "FrostIncludes.h"

namespace Frost
{

	class Camera
	{
	public:
		Camera(Vector3 posVal) {
			SetPos(posVal);
			SetFocalPoint(Vector3(posVal.x, posVal.y, posVal.z + 1.f));
			SetLookingAt(Vector3(0.f, 0.f, 1.f));
		};
		~Camera() = default;
		

		Vector3 GetPos() { return mPos; };
		void SetPos(Vector3 posVal) { mPos = posVal; };

		Vector3 GetFocalPoint() { return mFocalPoint; };
		void SetFocalPoint(Vector3 fpVal) { mFocalPoint = fpVal; };

		Vector3 GetLookingAt() { return mLookingAt; };
		void SetLookingAt(Vector3 lookAtVal) { mLookingAt = lookAtVal; };

		float GetSpeed() { return mSpeed; };
		void SetSpeed(float val) { mSpeed = val; };

	protected:
		float mSpeed = 2.f;
		Vector3 mPos;
		Vector3 mFocalPoint;
		Vector3 mLookingAt;


	private:

	};

}