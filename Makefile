TARGET = build/segmentador

SRCDIR = src
INCDIR = include
THIRDPARTY = third_party
BUILDDIR = build

CXX = g++
CXXFLAGS = -Wall -Wextra -std=c++17 -O2 -I$(INCDIR) -isystem $(THIRDPARTY)

SOURCES := $(wildcard $(SRCDIR)/app/*.cpp) \
           $(wildcard $(SRCDIR)/image/*.cpp) \
           $(wildcard $(SRCDIR)/graph/*.cpp) \
           $(wildcard $(SRCDIR)/methods/*.cpp)

OBJECTS = $(patsubst $(SRCDIR)/%.cpp,$(BUILDDIR)/%.o,$(SOURCES))

ifeq ($(OS),Windows_NT)
    MKDIR = if not exist "$(subst /,\,$(@D))" mkdir "$(subst /,\,$(@D))"
    MKDIR_BUILD = if not exist "$(subst /,\,$(BUILDDIR))" mkdir "$(subst /,\,$(BUILDDIR))"
    RMDIR = if exist "$(subst /,\,$(BUILDDIR))" rmdir /s /q "$(subst /,\,$(BUILDDIR))"
else
    MKDIR = mkdir -p $(@D)
    MKDIR_BUILD = mkdir -p $(BUILDDIR)
    RMDIR = rm -rf $(BUILDDIR)
endif

all: $(BUILDDIR) $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(OBJECTS) -o $@ -lm

$(BUILDDIR)/%.o: $(SRCDIR)/%.cpp
	@$(MKDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILDDIR):
	@$(MKDIR_BUILD)

run: all
	./$(TARGET)

clean:
	@$(RMDIR)

.PHONY: all run clean
