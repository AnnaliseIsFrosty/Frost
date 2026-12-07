#pragma once
#include "FrostIncludes.h"

namespace Frost
{

	class Camera
	{
	public:
		Camera(float xPos, float yPos, float zPos) : x(xPos), y(yPos), z(zPos) {};
		~Camera() = default;
		//void Update();

		float GetRadius() { return mRadius; };
		void SetRadius(float radVal) { mRadius = radVal; };

		float GetPosX() { return x; };
		float GetPosY() { return y; };
		float GetPosZ() { return z; };
		void SetPos(float xPos, float yPos, float zPos) { x = xPos; y = yPos; z = zPos; };

	protected:
		float mRadius = 5.f;
		float x; float y; float z;

	private:

	};

}