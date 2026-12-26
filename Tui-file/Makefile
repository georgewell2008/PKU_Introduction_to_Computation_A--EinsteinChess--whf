CXX ?= c++
LIB := ../thirdparty/FTXUI-6.1.9
CPPFLAGS += -I$(LIB)/include -I$(LIB)/src
CXXFLAGS += -std=c++17 -O2 -pthread -MMD -MP
LIBSRC := $(shell sed -n 's/^  \(src\/ftxui\/.*\.cpp\)$$/\1/p' $(LIB)/CMakeLists.txt)
OBJ := $(patsubst src/%.cpp,build/%.o,$(LIBSRC))
einstein: build/main.o $(OBJ)
	$(CXX) -pthread $^ -o $@
build/main.o: main.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
build/%.o: $(LIB)/src/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
-include $(OBJ:.o=.d) build/main.d
