# Smart Crop Recommendation System - Extended
# Simple build without CMake:  make && ./SmartCrop     tests:  make test
#
# macOS (Homebrew):   brew install libsodium nlohmann-json pkg-config   (curl ships with macOS)

CXX      ?= clang++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
BREW     := $(shell command -v brew >/dev/null 2>&1 && brew --prefix)

ifneq ($(BREW),)
  INCLUDES += -I$(BREW)/include
  LIBDIRS  += -L$(BREW)/lib
endif
SODIUM_CFLAGS := $(shell pkg-config --cflags libsodium 2>/dev/null)
SODIUM_LIBS   := $(shell pkg-config --libs libsodium 2>/dev/null || echo -lsodium)
LIBS := $(SODIUM_LIBS) -lcurl

CORE := AuthManager.cpp UserRepository.cpp PasswordHasher.cpp CropManager.cpp \
        RecommendationEngine.cpp HistoryManager.cpp FavoritesManager.cpp \
        AIService.cpp knowledge/KnowledgeRetriever.cpp
PLATFORM := platform/core/Core.cpp platform/knowledge/KnowledgeBase.cpp \
            platform/modules/Advisors.cpp platform/modules/Market.cpp \
            platform/modules/Planners.cpp platform/modules/Reminders.cpp \
            platform/ai/PlatformAIContext.cpp platform/ui/PlatformMenus.cpp

.PHONY: all test clean knowledge

all: SmartCrop AdminSetup ImportCrops

SmartCrop: main.cpp $(CORE) $(PLATFORM) $(wildcard *.h platform/*/*.h knowledge/*.h)
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SODIUM_CFLAGS) main.cpp $(CORE) $(PLATFORM) $(LIBDIRS) $(LIBS) -o $@

AdminSetup: AdminSetup.cpp AuthManager.cpp UserRepository.cpp PasswordHasher.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SODIUM_CFLAGS) $^ $(LIBDIRS) $(SODIUM_LIBS) -o $@

ImportCrops: ImportCrops.cpp CropManager.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) $^ -o $@

platform_tests: tests/platform_tests.cpp $(CORE) $(PLATFORM)
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SODIUM_CFLAGS) $^ $(LIBDIRS) $(LIBS) -o $@

test: platform_tests
	./platform_tests

knowledge:
	python3 tools/build_knowledge.py

clean:
	rm -f SmartCrop AdminSetup ImportCrops platform_tests
