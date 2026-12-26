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
			/* The same buffer, as the game reuses it. */
			wchar_t text[] = L"Potion of Healing 1";
			const uint64_t first = TextMotionPredictor::MakeTextId(0x1234, text);
			text[18] = L'2';
			Assert::IsTrue(first != TextMotionPredictor::MakeTextId(0x1234, text));
		}
	};
}
