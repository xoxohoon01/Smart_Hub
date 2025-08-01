SRCDIR := src
INCDIR := include
OBJDIR := obj
BINDIR := bin

CC := gcc

SOURCES := $(wildcard $(SRCDIR)/*.c)
OBJECTS := ${patsubst $(SRCDIR)/%.c, $(OBJDIR)/%.o, $(SOURCES)}
#CFLAGS := -Wall -Wextra -std=c11 -g -I$(INCDIR) $(shell mysql_config --cflags)
CFLAGS := -Wall -g -I$(INCDIR) $(shell mysql_config --cflags) -L/usr/lib/mysql -lmysqlclient -pthread
LDFLAGS := $(shell mysql_config --libs) -pthread
RM := rm -f
OUT := $(BINDIR)/smart_hub_server

.PHONY: all
all: dirs $(OUT)

.PHONY: dirs
dirs:
	@mkdir -p $(OBJDIR) $(BINDIR)

$(OUT): $(OBJECTS)
	@echo "Linking $(OUT)..."
	$(CC) -o $@ $(OBJECTS) $(LDFLAGS) # CFLAGS는 컴파일 시에만 사용되므로 링킹 단계에서는 제거합니다.
	@echo "Build successful: $(OUT)"

$(OBJDIR)/%.o: $(SRCDIR)/%.c $(INCDIR)/*.h
	@echo "Compiling $< to $@..."
	$(CC) $(CFLAGS) -c $< -o $@

.PHONY: clean
clean:
	@echo "Cleaning build files..."
	$(RM) $(OUT)
	$(RM) $(OBJECTS) # obj/ 폴더의 .o 파일들을 삭제합니다.
	@rmdir --ignore-fail-on-non-empty $(OBJDIR) $(BINDIR) 2>/dev/null || true # 비어있는 디렉토리만 삭제하거나 실패 무시
	@echo "Clean complete."
