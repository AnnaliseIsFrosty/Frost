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
			SetForwardVector(Vector3(0.f, 0.f, 1.f));
			SetUpVector(Vector3(0.f, 1.f, 0.f));
			SetRightVector(Vector3(1.f, 0.f, 0.f));
		};
		~Camera() = default;
		
		// Rotate up and look vector about the right vector
		void Pitch(float angle) // From Frank Luna book
		{
			Matrix rotationMatrix = XMMatrixRotationAxis(mRightVector, angle);
			mUpVector = XMVector3TransformNormal(mUpVector, rotationMatrix);
			mForwardVector = XMVector3TransformNormal(mForwardVector, rotationMatrix);
		}

		// Rotate the basis vectors about the world y-axis
		void RotateY(float angle) // From Frank Luna book
		{
			Matrix rotationMatrix = XMMatrixRotationY(angle);
			mRightVector = XMVector3TransformNormal(mRightVector, rotationMatrix);
			mUpVector = XMVector3TransformNormal(mUpVector, rotationMatrix);
			mForwardVector = XMVector3TransformNormal(mForwardVector, rotationMatrix);
		}

		float GetSpeed()							{ return mSpeed; };
		void SetSpeed(float val)					{ mSpeed = val; };

		float GetFOV()								{ return mFOV; };
		void SetFOV(float fovVal)					{ mFOV = fovVal;				UpdateProjMatrix(); };
		
		float GetNearPlane()						{ return mNearPlane;};
		void SetNearPlane(float nearPlaneVal)		{ mNearPlane = nearPlaneVal;	UpdateProjMatrix(); };
		
		float GetFarPlane()							{ return mFarPlane;};
		void SetFarPlane(float farPlaneVal)			{ mFarPlane = farPlaneVal;		UpdateProjMatrix(); };

		float GetAspectRatio()						{ return mAspectRatio; };
		void SetAspectRatio(float aspectVal)		{ mAspectRatio = aspectVal;		UpdateProjMatrix(); };

		Vector3 GetPos()							{ return mPos; };
		void SetPos(Vector3 posVal)					{ mPos = posVal;				UpdateViewMatrix(); };

		Vector3 GetFocalPoint()						{ return mFocalPoint; };
		void SetFocalPoint(Vector3 fpVal)			{ mFocalPoint = fpVal; };

		
		Vector3 GetForwardVector()					{ return mForwardVector; };
		void SetForwardVector(Vector3 forwardVal)	{ mForwardVector = forwardVal;	UpdateViewMatrix(); };
		
		Vector3 GetUpVector()						{ return mUpVector; };
		void SetUpVector(Vector3 upVal)				{ mUpVector = upVal;			UpdateViewMatrix(); };
		
		Vector3 GetRightVector()					{ return mRightVector; };
		void SetRightVector(Vector3 rightVal)		{ mRightVector = rightVal;		UpdateViewMatrix(); };

		Matrix GetViewMatrix() { return mViewMatrix; };
		Matrix GetProjMatrix() { return mProjMatrix; };

	protected:
		float mSpeed = 2.f;
		float mFOV = 90.f;
		float mAspectRatio;
		float mNearPlane = 1.f;
		float mFarPlane = 100.f;
		
		Vector3 mPos;
		Vector3 mFocalPoint;
		Vector3 mForwardVector;
		Vector3 mUpVector;
		Vector3 mRightVector;

		Matrix mViewMatrix = XMMatrixIdentity();
		Matrix mProjMatrix = XMMatrixIdentity();


	private:
		void UpdateProjMatrix() { mProjMatrix = XMMatrixPerspectiveFovLH(mFOV, mAspectRatio, mNearPlane, mFarPlane); };
		void UpdateViewMatrix() // From Frank Luna book
		{
			// Re-orthogonalisation
			mForwardVector	= XMVector3Normalize(mForwardVector);
			mUpVector		= XMVector3Normalize(XMVector3Cross(mForwardVector, mRightVector));
			mRightVector	= XMVector3Cross(mUpVector, mForwardVector);

			float x = -((Vector3)XMVector3Dot(mPos, mRightVector)).x;
			float y = -((Vector3)XMVector3Dot(mPos, mUpVector)).x;
			float z = -((Vector3)XMVector3Dot(mPos, mForwardVector)).x;

			mViewMatrix(0, 0) = mRightVector.x; 
			mViewMatrix(1, 0) = mRightVector.y;
			mViewMatrix(2, 0) = mRightVector.z;
			mViewMatrix(3, 0) = x;
			
			mViewMatrix(0, 1) = mUpVector.x; 
			mViewMatrix(1, 1) = mUpVector.y;
			mViewMatrix(2, 1) = mUpVector.z;
			mViewMatrix(3, 1) = y;
			
			mViewMatrix(0, 2) = mForwardVector.x; 
			mViewMatrix(1, 2) = mForwardVector.y;
			mViewMatrix(2, 2) = mForwardVector.z;
			mViewMatrix(3, 2) = z;
			
			mViewMatrix(0, 3) = 0.f; 
			mViewMatrix(1, 3) = 0.f;
			mViewMatrix(2, 3) = 0.f;
			mViewMatrix(3, 3) = 1.f;

		}
	};

}