#pragma once
#include "FrostIncludes.h"

namespace Frost
{
	struct Pos
	{
		float x; float y; float z;
	};

	class Camera
	{
	public:
		Camera(float xPos, float yPos, float zPos) {
			SetPos(xPos, yPos, zPos);
			SetFocalPoint(xPos, yPos, zPos + 1.f);
		};
		~Camera() = default;
		//void Update();

		float GetRadius() { return mRadius; };
		void SetRadius(float radVal) { mRadius = radVal; };

		float GetPosX() { return mPos.x; }; float GetPosY() { return mPos.y; }; float GetPosZ() { return mPos.z; };
		void SetPos(float xPos, float yPos, float zPos) { mPos.x = xPos;     mPos.y = yPos;     mPos.z = zPos; };
		
		float GetFocalPointX() { return mFocalPoint.x; }; float GetFocalPointY() { return mFocalPoint.y; }; float GetFocalPointZ() { return mFocalPoint.z; };
		void SetFocalPoint(float x, float y, float z)   { mFocalPoint.x = x; mFocalPoint.y = y; mFocalPoint.z = z; };

		float GetLookingAtX() { return mLookingAt.x; }; float GetLookingAtY() { return mLookingAt.y; }; float GetLookingAtZ() { return mLookingAt.z; };
		void SetLookingAt(float x, float y, float z) { mLookingAt.x = x; mLookingAt.y = y; mLookingAt.z = z; };

	protected:
		float mRadius = 5.f;
		Pos mPos;
		Pos mFocalPoint;
		Pos mLookingAt;


	private:

	};

}