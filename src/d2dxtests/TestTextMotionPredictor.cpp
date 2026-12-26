#include "pch.h"
#include "CppUnitTest.h"

#include "../d2dx/TextMotionPredictor.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace d2dx;

namespace d2dxtests
{
	TEST_CLASS(TestTextMotionPredictor)
	{
	public:
		TEST_METHOD(TextsDifferingOnlyAtTheEndGetDifferentIds)
		{
			wchar_t text[] = L"Potion of Healing 1";
			const uint32_t first = TextMotionPredictor::HashText(text);
			text[18] = L'2';
			Assert::IsTrue(first != TextMotionPredictor::HashText(text));
		}
	};
}
