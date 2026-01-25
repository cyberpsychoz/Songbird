CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2 -I./include -I./src
LDFLAGS = $(shell pkg-config --libs libcurl) -pthread

MINGW_CXX = x86_64-w64-mingw32-g++
CURL_WIN = deps/win/curl-8.11.1_1-win64-mingw
MINGW_CXXFLAGS = -std=c++17 -Wall -Wextra -O2 -I./include -I./src -I$(CURL_WIN)/include -DCURL_STATICLIB
MINGW_LDFLAGS = -static -L$(CURL_WIN)/lib \
	-lcurl -lngtcp2 -lngtcp2_crypto_quictls -lnghttp3 -lnghttp2 \
	-lssh2 -lssl -lcrypto -lpsl -lbrotlidec -lbrotlicommon \
	-lzstd -lz -lws2_32 -lwldap32 -lcrypt32 -lbcrypt -pthread

SRC_DIR = src
BUILD_DIR = build
WIN_BUILD_DIR = build-win

SOURCES = $(SRC_DIR)/main.cpp \
          $(SRC_DIR)/cli/cli.cpp \
          $(SRC_DIR)/ollama/ollama_client.cpp \
          $(SRC_DIR)/git/git_manager.cpp \
          $(SRC_DIR)/context/context_manager.cpp \
          $(SRC_DIR)/tasks/task_processor.cpp \
          $(SRC_DIR)/utils/utils.cpp \
          $(SRC_DIR)/osint/osint_engine.cpp \
          $(SRC_DIR)/osint/http_client.cpp \
          $(SRC_DIR)/osint/rate_limiter.cpp \
          $(SRC_DIR)/osint/scrapers/scraper_factory.cpp \
          $(SRC_DIR)/osint/scrapers/technical/github_scraper.cpp \
          $(SRC_DIR)/osint/scrapers/technical/gitlab_scraper.cpp \
          $(SRC_DIR)/osint/scrapers/technical/stackoverflow_scraper.cpp \
          $(SRC_DIR)/osint/scrapers/technical/hackernews_scraper.cpp \
          $(SRC_DIR)/osint/scrapers/technical/devto_scraper.cpp \
          $(SRC_DIR)/osint/scrapers/western/reddit_scraper.cpp \
          $(SRC_DIR)/osint/scrapers/western/twitter_scraper.cpp \
          $(SRC_DIR)/osint/scrapers/western/instagram_scraper.cpp \
          $(SRC_DIR)/osint/scrapers/western/linkedin_scraper.cpp \
          $(SRC_DIR)/osint/scrapers/russian/vk_scraper.cpp \
          $(SRC_DIR)/osint/scrapers/russian/telegram_scraper.cpp \
          $(SRC_DIR)/osint/scrapers/russian/ok_scraper.cpp \
          $(SRC_DIR)/osint/analyzers/profile_analyzer.cpp \
          $(SRC_DIR)/osint/reports/report_generator.cpp \
          $(SRC_DIR)/osint/storage/result_storage.cpp

WIN_SOURCES = $(SOURCES) $(SRC_DIR)/win_compat.cpp

OBJECTS = $(SOURCES:$(SRC_DIR)/%.cpp=$(BUILD_DIR)/%.o)
WIN_OBJECTS = $(WIN_SOURCES:$(SRC_DIR)/%.cpp=$(WIN_BUILD_DIR)/%.o)
TARGET = $(BUILD_DIR)/songbird
WIN_TARGET = $(WIN_BUILD_DIR)/songbird.exe

.PHONY: all clean install windows release release-win

all: $(TARGET)

$(TARGET): $(OBJECTS)
	@mkdir -p $(dir $@)
	$(CXX) $(OBJECTS) -o $@ $(LDFLAGS)
	@echo "Build complete: $@"

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

windows: $(WIN_TARGET)

$(WIN_TARGET): $(WIN_OBJECTS)
	@mkdir -p $(dir $@)
	$(MINGW_CXX) $(WIN_OBJECTS) -o $@ $(MINGW_LDFLAGS)
	@echo "Windows build complete: $@"

$(WIN_BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp
	@mkdir -p $(dir $@)
	$(MINGW_CXX) $(MINGW_CXXFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD_DIR) $(WIN_BUILD_DIR)

install: $(TARGET)
	install -m 755 $(TARGET) /usr/local/bin/
	install -m 644 scripts/context_analyzer.py /usr/local/share/songbird/

run: $(TARGET)
	./$(TARGET)

debug: CXXFLAGS += -g -DDEBUG
debug: clean all

release: all
	@mkdir -p release
	cp $(TARGET) release/songbird-linux-x86_64
	strip release/songbird-linux-x86_64
	@echo "Linux release: release/songbird-linux-x86_64"

release-win: windows
	@mkdir -p release
	cp $(WIN_TARGET) release/songbird-windows-x86_64.exe
	x86_64-w64-mingw32-strip release/songbird-windows-x86_64.exe 2>/dev/null || true
	@echo "Windows release: release/songbird-windows-x86_64.exe"
