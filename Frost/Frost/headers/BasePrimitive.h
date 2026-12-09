#pragma once
#include "FrostIncludes.h"

namespace Frost
{

	class BasePrimitive
	{
	public:
		BasePrimitive() = default;
		BasePrimitive(Vector3 posVal) : mPos(posVal) {};
		BasePrimitive(Vector3 posVal, Vector3 scaleVal) : mPos(posVal), mScale(scaleVal) {};
		BasePrimitive(Vector3 posVal, Vector3 scaleVal, Vector3 rotVal) : mPos(posVal), mScale(scaleVal), mRotation(rotVal) {};
		~BasePrimitive() = default;

		virtual std::string GetPrimitiveType() = 0;

		Vector3 GetPos() { return mPos; };
		void SetPos(Vector3 posVal) { mPos = posVal; };

		Vector3 GetScale() { return mScale; };
		void SetScale(Vector3 scaleVal) { mScale = scaleVal; };

		Vector3 GetRotation() { return mRotation; };
		void SetRotation(Vector3 rotVal) { mRotation = rotVal; };

		std::string GetShader() { return mShader; };
		void SetShader(std::string name) { mShader = name; };

	protected:
		Vector3 mPos;
		Vector3 mScale;
		Vector3 mRotation;

		std::string mPrimitiveType;
		std::string mShader = "identity";

	private:

	};

}