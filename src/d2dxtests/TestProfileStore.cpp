/*
	This file is part of D2DX.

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
#include "../d2dx/ProfileStore.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace d2dx;

namespace d2dxtests
{
	TEST_CLASS(TestProfileStore)
	{
		std::string _root;

		static void DeleteFolderFiles(const std::string& folder)
		{
			WIN32_FIND_DATAA findData;
			HANDLE handle = FindFirstFileA((folder + "\\*").c_str(), &findData);
			if (handle != INVALID_HANDLE_VALUE)
			{
				do
				{
					DeleteFileA((folder + "\\" + findData.cFileName).c_str());
				} while (FindNextFileA(handle, &findData));
				FindClose(handle);
			}
			RemoveDirectoryA(folder.c_str());
		}

		void WriteRootFile(const char* name, const char* text)
		{
			FILE* file = nullptr;
			Assert::AreEqual(0, (int32_t)fopen_s(&file, (_root + name).c_str(), "wb"));
			fputs(text, file);
			fclose(file);
		}

		void Clean()
		{
			DeleteFolderFiles(_root + "d2dx-profiles");
			DeleteFolderFiles(_root + "d2dx-presets");
			DeleteFolderFiles(_root.substr(0, _root.size() - 1));
		}

	public:
		TEST_METHOD_INITIALIZE(SetUp)
		{
			char temp[MAX_PATH];
			GetTempPathA(MAX_PATH, temp);
			_root = std::string(temp) + "d2dx-test-profiles-" + std::to_string(GetCurrentProcessId()) + "\\";
			Clean();
			CreateDirectoryA(_root.c_str(), nullptr);
		}

		TEST_METHOD_CLEANUP(TearDown)
		{
			Clean();
		}

		TEST_METHOD(TestFirstStartCreatesDefault)
		{
			ProfileStore store(_root);
			Assert::AreEqual(std::string("Default"), store.Initialize("defaults"));

			std::string text;
			Assert::IsTrue(store.Load("Default", text));
			Assert::AreEqual(std::string("defaults"), text);
			Assert::AreEqual((size_t)1, store.List().size());
		}

		TEST_METHOD(TestFirstStartTakesOverOlderFiles)
		{
			WriteRootFile("d2dx.cfg", "old settings");
			CreateDirectoryA((_root + "d2dx-presets").c_str(), nullptr);
			WriteRootFile("d2dx-presets\\Stream.cfg", "old preset");

			ProfileStore store(_root);
			store.Initialize("defaults");

			std::string text;
			Assert::IsTrue(store.Load("Default", text));
			Assert::AreEqual(std::string("old settings"), text);
			Assert::IsTrue(store.Load("Stream", text));
			Assert::AreEqual(std::string("old preset"), text);

			/* Only the first time: a deleted profile does not come back. */
			Assert::IsTrue(store.Delete("Stream"));
			store.Initialize("defaults");
			Assert::IsFalse(store.Exists("Stream"));
		}

		TEST_METHOD(TestActiveProfileIsRemembered)
		{
			ProfileStore store(_root);
			store.Initialize("defaults");
			Assert::IsTrue(store.Create("Hardcore", "hc"));
			Assert::IsTrue(store.SetActive("Hardcore"));

			Assert::AreEqual(std::string("Hardcore"), ProfileStore(_root).Initialize("defaults"));

			Assert::IsTrue(store.Delete("Hardcore"));
			Assert::AreEqual(std::string("Default"), store.GetActive());
		}

		TEST_METHOD(TestSaveKeepsABackup)
		{
			ProfileStore store(_root);
			store.Initialize("first");
			Assert::IsTrue(store.Save("Default", "second"));

			std::string text;
			Assert::IsTrue(store.Load("Default", text));
			Assert::AreEqual(std::string("second"), text);
			Assert::AreEqual((size_t)1, store.List().size());
			Assert::IsTrue(GetFileAttributesA((_root + "d2dx-profiles\\Default.cfg.bak").c_str()) != INVALID_FILE_ATTRIBUTES);
		}

		TEST_METHOD(TestCreateAndDeleteRefusals)
		{
			ProfileStore store(_root);
			store.Initialize("defaults");

			Assert::IsFalse(store.Create("default", "taken"));
			Assert::IsFalse(store.Create("..\\evil", "x"));
			Assert::IsFalse(store.Delete("Default"));
			Assert::IsFalse(store.Delete("DEFAULT"));
			Assert::IsTrue(store.Exists("Default"));
		}

		TEST_METHOD(TestNames)
		{
			Assert::IsTrue(ProfileStore::IsValidName("Mon profil_2-b"));
			Assert::IsFalse(ProfileStore::IsValidName(""));
			Assert::IsFalse(ProfileStore::IsValidName(" x"));
			Assert::IsFalse(ProfileStore::IsValidName("x "));
			Assert::IsFalse(ProfileStore::IsValidName("a/b"));
			Assert::IsFalse(ProfileStore::IsValidName("a.b"));
			Assert::IsFalse(ProfileStore::IsValidName("con"));
			Assert::IsFalse(ProfileStore::IsValidName("LPT1"));
			Assert::IsFalse(ProfileStore::IsValidName(std::string(49, 'a')));
		}
	};
}
