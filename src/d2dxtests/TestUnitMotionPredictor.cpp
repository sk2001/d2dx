#include "pch.h"
#include "CppUnitTest.h"

#include <set>

#include "../d2dx/UnitMotionPredictor.h"
#include "../d2dx/TextMotionPredictor.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace d2dx;

namespace d2dxtests
{
	struct FakeGameHelper final : IGameHelper
	{
		mutable uint32_t ids[3] = { 0, 70001, 70002 };
		mutable Offset positions[3] = { { 0, 0 }, { 0, 0 }, { 0, 0 } };
		std::set<uint32_t> gone;

		GameVersion GetVersion() const override { return {}; }
		const char* GetVersionString() const override { return {}; }
		uint32_t ScreenOpenMode() const override { return {}; }
		Size GetConfiguredGameSize() const override { return {}; }
		GameAddress IdentifyGameAddress( _In_ uint32_t returnAddress) const override { return {}; }
		TextureCategory GetTextureCategoryFromHash( _In_ uint32_t textureHash) const override { return {}; }
		TextureCategory RefineTextureCategoryFromGameAddress( _In_ TextureCategory previousCategory, _In_ GameAddress gameAddress) const override { return {}; }
		bool TryApplyInGameFpsFix() override { return {}; }
		bool TryApplyMenuFpsFix() override { return {}; }
		bool TryApplyInGameSleepFixes() override { return {}; }
		void* GetFunction( _In_ D2Function function) const override { return {}; }
		DrawParameters GetDrawParameters( _In_ const D2::CellContext* cellContext) const override { return {}; }
		D2::UnitAny* GetPlayerUnit() const override { return {}; }
		Offset GetUnitPos( _In_ const D2::UnitAny* unit) const override { return positions[(const uint32_t*)unit - ids]; }
		D2::UnitType GetUnitType( _In_ const D2::UnitAny* unit) const override { return D2::UnitType::Monster; }
		uint32_t GetUnitId( _In_ const D2::UnitAny* unit) const override { return *(const uint32_t*)unit; }
		D2::UnitAny* FindUnit( _In_ uint32_t unitId, _In_ D2::UnitType unitType) const override { for (auto& id : ids) { if (id && id == unitId && !gone.count(id)) { return (D2::UnitAny*)&id; } } return nullptr; }
		int32_t GetCurrentAct() const override { return {}; }
		bool IsGameMenuOpen() const override { return {}; }
		bool IsInGame() const override { return {}; }
		bool IsProjectDiablo2() const override { return {}; }
	};

	struct FakeRenderContext final : IRenderContext
	{
		HWND GetHWnd() const override { return {}; }
		void LoadGammaTable( _In_reads_(valueCount) const uint32_t* values, _In_ uint32_t valueCount) override {  }
		void BeginGpuFrame() override {  }
		uint32_t BulkWriteVertices( _In_reads_(vertexCount) const Vertex* vertices, _In_ uint32_t vertexCount) override { return {}; }
		TextureCacheLocation UpdateTexture( _In_ const Batch& batch, _In_reads_(tmuDataSize) const uint8_t* tmuData, _In_ uint32_t tmuDataSize) override { return {}; }
		void Draw( _In_ const Batch& batch, _In_ uint32_t startVertexLocation) override {  }
		void Present() override {  }
		void SetFrameHasText(bool hasText) override {  }
		bool IsDeviceLost() const override { return {}; }
		void Release() override {  }
		Size GetWindowSize() const override { return { 0, 0 }; }
		void WriteToScreen( _In_reads_(width * height) const uint32_t* pixels, _In_ int32_t width, _In_ int32_t height, bool isCinematic) override {  }
		void SetPalette( _In_ int32_t paletteIndex, _In_reads_(256) const uint32_t* palette) override {  }
		Options options;
		const Options& GetOptions() const override { return options; }
		ITextureCache* GetTextureCache( _In_ const Batch& batch) const override { return {}; }
		void SetSizes( _In_ Size gameSize, _In_ Size windowSize) override {  }
		void GetCurrentMetrics( _Out_opt_ Size* gameSize, _Out_opt_ Rect* renderRect, _Out_opt_ Size* desktopSize) const override {  }
		void ToggleFullscreen() override {  }
		int32_t GetWindowMode() const override { return {}; }
		void RequestWindowUpdate( _In_ int32_t mode) override {  }
		void RefreshCursorClip() override {  }
		void RequestScreenshot() override {  }
		std::string GetDiagnosticText() const override { return {}; }
		float GetFrameTime() const override { return {}; }
		int32_t GetFrameTimeFp() const override { return 65536 / 100; }
		ScreenMode GetScreenMode() const override { return {}; }
	};

	TEST_CLASS(TestUnitMotionPredictor)
	{
	public:
		TEST_METHOD(ShadowFollowsItsUnitWhenTheListIsCompacted)
		{
			auto game = std::make_shared<FakeGameHelper>();
			FakeRenderContext renderContext;
			UnitMotionPredictor predictor{ game };

			const D2::UnitAny* first = (const D2::UnitAny*)&game->ids[1];
			const D2::UnitAny* second = (const D2::UnitAny*)&game->ids[2];
			predictor.GetOffset(first);
			predictor.GetOffset(second);
			predictor.SetUnitScreenPos(first, 10, 10);
			predictor.SetUnitScreenPos(second, 200, 200);

			/* The second unit walks, then the first one disappears and the second takes its place. */
			predictor.Update(&renderContext);
			game->positions[2] = { 65536, 0 };
			predictor.Update(&renderContext);
			game->gone.insert(70001);
			predictor.Update(&renderContext);

			/* The first unit comes back: it gets a place of its own. */
			game->gone.clear();
			predictor.GetOffset(first);
			predictor.SetUnitScreenPos(first, 10, 10);
			Assert::AreEqual(0, predictor.GetOffsetForShadow(10, 10).x);

			const Offset expected = predictor.GetOffset(second);
			const Offset shadow = predictor.GetOffsetForShadow(200, 200);

			Assert::IsTrue(expected.x != 0 || expected.y != 0);
			Assert::AreEqual(expected.x, shadow.x);
			Assert::AreEqual(expected.y, shadow.y);
		}
	};

	TEST_CLASS(TestTextFollowing)
	{
	public:
		TEST_METHOD(ALabelDrawnFromAnotherBufferKeepsGliding)
		{
			auto game = std::make_shared<FakeGameHelper>();
			FakeRenderContext renderContext;
			TextMotionPredictor predictor{ game };
			predictor.Update(&renderContext);

			predictor.GetOffset(1000, 42, { 100, 100 });
			predictor.Update(&renderContext);
			predictor.GetOffset(1000, 42, { 120, 100 });
			predictor.Update(&renderContext);

			/* Still on its way from 100 to 120, so it is drawn behind the position the game asks for. */
			Assert::IsTrue(predictor.GetOffset(2000, 42, { 120, 100 }).x < 0);
			/* Another text there starts where it is. */
			Assert::AreEqual(0, predictor.GetOffset(3000, 43, { 120, 100 }).x);
		}
	};
}
