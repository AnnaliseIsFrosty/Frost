#pragma once
#include "FrostIncludes.h"
#include "BasePrimitive.h"


namespace Frost {

	class CubePrimitive : public BasePrimitive
	{
	public:
		CubePrimitive()																								{ mPrimitiveType = "cube"; };
		CubePrimitive(Vector3 posVal)									: BasePrimitive(posVal)						{ mPrimitiveType = "cube"; };
		CubePrimitive(Vector3 posVal, Vector3 scaleVal)					: BasePrimitive(posVal, scaleVal)			{ mPrimitiveType = "cube"; };
		CubePrimitive(Vector3 posVal, Vector3 scaleVal, Vector3 rotVal)	: BasePrimitive(posVal, scaleVal, rotVal)	{ mPrimitiveType = "cube"; };
		//CubePrimitive(Vector3 dimVal) : mDimensions(dimVal) {};
		~CubePrimitive() = default;

		virtual std::string GetPrimitiveType() override { return mPrimitiveType; };

		//Vector3 GetDimensions() { return mDimensions; };

	private:
		//Vector3 mDimensions = Vector3(1, 1, 1);

	};

}