CXX := g++
CXXFLAGS := -std=c++20 -Wall -Wextra -pedantic -O2
CPPFLAGS := -MMD -MP

warehouse: main.o
	$(CXX) $(CXXFLAGS) $^ -o $@

warehouse_tests: tests.o
	$(CXX) $(CXXFLAGS) $^ -o $@

test: warehouse warehouse_tests
	./warehouse_tests
	bash console_test.sh

clean:
	$(RM) warehouse warehouse_tests main.o tests.o main.d tests.d

-include main.d tests.d
.PHONY: test clean
