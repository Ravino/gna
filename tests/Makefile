CXX ?= g++
GNA_PREFIX ?= /usr/local

CPPFLAGS += -I$(GNA_PREFIX)/include/gna -I$(GNA_PREFIX)/include/gna3
CXXFLAGS ?= -O2 -std=c++17 -Wall
LDLIBS += -L$(GNA_PREFIX)/lib -lgna -Wl,-rpath,$(GNA_PREFIX)/lib

PROGS := conv_test conv1d_test desc_probe device_version_probe affine_probe gmm_probe recurrent_probe \
	 padcheck padcheck_bias padcheck_sep padcheck_sep2

all: $(PROGS) abi_smoke

%: %.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< -o $@ $(LDLIBS)

abi_smoke: abi_smoke.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< -o $@ -ldl

clean:
	rm -f $(PROGS) abi_smoke

.PHONY: all clean
