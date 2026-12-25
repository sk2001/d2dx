/*
	This file is part of D2DX.

	Copyright (C) 2021  Bolrog

	D2DX is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	D2DX is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with D2DX.  If not, see <https://www.gnu.org/licenses/>.
*/
#include "pch.h"
#include "CppUnitTest.h"
#include "../d2dx/Vertex.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace d2dx;

namespace d2dxtests
{
	TEST_CLASS(TestVertex)
	{
	public:
		TEST_METHOD(TestDefaultVertexIsZero)
		{
			Vertex v;
			Assert::AreEqual(0, v.GetX());
			Assert::AreEqual(0, v.GetY());
			Assert::AreEqual(0, v.GetSurfaceId());
			Assert::AreEqual(0u, v.GetColor());
			Assert::IsFalse(v.IsChromaKeyEnabled());
		}

		TEST_METHOD(TestConstructorKeepsTheFields)
		{
			Vertex v(-120, 479, 33, 500, 0xAABBCCDDu, true, 7, 3, 16383);
			Assert::AreEqual(-120, v.GetX());
			Assert::AreEqual(479, v.GetY());
			Assert::AreEqual(16383, v.GetSurfaceId());
			Assert::AreEqual(0xAABBCCDDu, v.GetColor());
			Assert::IsTrue(v.IsChromaKeyEnabled());
		}

		TEST_METHOD(TestSurfaceIdAndChromaKeyAreIndependent)
		{
			Vertex v(0, 0, 0, 0, 0, true, 0, 0, 5);
			v.SetSurfaceId(9000);
			Assert::AreEqual(9000, v.GetSurfaceId());
			Assert::IsTrue(v.IsChromaKeyEnabled());

			Vertex w(0, 0, 0, 0, 0, false, 0, 0, 16383);
			w.SetSurfaceId(1);
			Assert::AreEqual(1, w.GetSurfaceId());
			Assert::IsFalse(w.IsChromaKeyEnabled());
		}

		TEST_METHOD(TestOffsetAndPosition)
		{
			Vertex v(100, 200, 0, 0, 0, false, 0, 0, 0);
			v.AddOffset(-150, 40);
			Assert::AreEqual(-50, v.GetX());
			Assert::AreEqual(240, v.GetY());
			v.SetPosition(1279, 1);
			Assert::AreEqual(1279, v.GetX());
			Assert::AreEqual(1, v.GetY());
		}
	};
}
