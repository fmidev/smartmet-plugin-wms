SUBNAME = wms
SPEC = smartmet-plugin-$(SUBNAME)
INCDIR = smartmet/plugins/$(SUBNAME)

REQUIRES = gdal jsoncpp cairo fmt librsvg ctpp2 configpp webp icu-i18n

include $(or $(PREFIX),$(shell smartbuildcfg --prefix))/share/smartmet/devel/makefile.inc

sysconfdir ?= /etc

# Compiler options

FLAGS += -Wno-maybe-uninitialized -Wno-variadic-macros -Wno-deprecated-declarations

DEFINES = -DUNIX -D_REENTRANT

# CMYK PDF output of press products (qpdf >= 10.3), sets WMS_PRESS_CMYK
include press-cmyk.mk
ifeq ($(WMS_PRESS_CMYK),1)
  # "override" so that the define survives a command line CFLAGS=... (as the RPM build passes for
  # the WITHOUT_* options); the source list and -lqpdf below follow the same variable
  override CFLAGS += -DWMS_WITH_PRESS_CMYK
  PRESS_QPDF_LIBS := -lqpdf
endif

# Local-build override for smartmet-library-dynlib: point DYNLIB_STAGE at
# a staging tree (e.g. $HOME/smartmet-dynlib-staging) to link against a
# not-yet-installed copy. If the directory does not exist, the build
# falls back to the system-installed headers and library, which is what
# the RPM / CI build uses.
DYNLIB_STAGE ?= $(HOME)/smartmet-dynlib-staging
ifneq ($(wildcard $(DYNLIB_STAGE)/include/smartmet/dynlib),)
  INCLUDES += -I$(DYNLIB_STAGE)/include/smartmet
  DYNLIB_LIB_FLAGS := -L$(DYNLIB_STAGE)/lib64 -Wl,-rpath,$(DYNLIB_STAGE)/lib64
endif

# Pango (with fontconfig) measures the text of the unicode layout of press textblocks; not one of the
# REQUIRES names of makefile.inc
INCLUDES += $(shell pkg-config --cflags pangocairo)
PANGO_LIBS := $(shell pkg-config --libs pangocairo)

LIBS += $(PREFIX_LDFLAGS) \
	-lsmartmet-grid-content \
	-lsmartmet-grid-files \
	-lsmartmet-timeseries \
	-lsmartmet-spine \
	-lsmartmet-newbase \
	-lsmartmet-macgyver \
	-lsmartmet-trax \
	-lsmartmet-gis \
	-lsmartmet-giza \
	-lsmartmet-locus \
	$(DYNLIB_LIB_FLAGS) -lsmartmet-dynlib \
	$(REQUIRED_LIBS) \
	-lboost_thread \
	-lboost_regex \
	-lboost_iostreams \
	-lbz2 -lz \
	-lheatmap \
	-llcms2 $(PRESS_QPDF_LIBS) $(PANGO_LIBS) \
	-lprotobuf

# Templates

TEMPLATES = $(wildcard tmpl/*.tmpl)
BYTECODES = $(TEMPLATES:%.tmpl=%.c2t)

# What to install

LIBFILE = $(SUBNAME).so

# Compilation directories

vpath %.cpp $(SUBNAME)
vpath %.h $(SUBNAME)

# The files to be compiled

SRCS = $(wildcard $(SUBNAME)/*.cpp)
HDRS = $(wildcard $(SUBNAME)/*.h)
OBJS = $(patsubst %.cpp, obj/%.o, $(notdir $(SRCS)))

WMS_SRCS = $(wildcard $(SUBNAME)/wms/*.cpp)
WMS_OBJS = $(patsubst $(SUBNAME)/wms/%.cpp, obj/wms/%.o, $(WMS_SRCS))

OGC_SRCS = $(wildcard $(SUBNAME)/ogc/*.cpp)
OGC_OBJS = $(patsubst $(SUBNAME)/ogc/%.cpp, obj/ogc/%.o, $(OGC_SRCS))

WMTS_SRCS = $(wildcard $(SUBNAME)/wmts/*.cpp)
WMTS_OBJS = $(patsubst $(SUBNAME)/wmts/%.cpp, obj/wmts/%.o, $(WMTS_SRCS))

TILES_SRCS = $(wildcard $(SUBNAME)/tiles/*.cpp)
TILES_OBJS = $(patsubst $(SUBNAME)/tiles/%.cpp, obj/tiles/%.o, $(TILES_SRCS))

GRIDDING_SRCS = $(wildcard $(SUBNAME)/gridding/*.cpp)
GRIDDING_OBJS = $(patsubst $(SUBNAME)/gridding/%.cpp, obj/gridding/%.o, $(GRIDDING_SRCS))

PRESS_SRCS = $(wildcard $(SUBNAME)/press/*.cpp)
ifneq ($(WMS_PRESS_CMYK),1)
  PRESS_SRCS := $(filter-out $(SUBNAME)/press/PdfCmyk.cpp, $(PRESS_SRCS))
endif
PRESS_OBJS = $(patsubst $(SUBNAME)/press/%.cpp, obj/press/%.o, $(PRESS_SRCS))

OBJS += $(WMS_OBJS) $(OGC_OBJS) $(WMTS_OBJS) $(TILES_OBJS) $(GRIDDING_OBJS) $(PRESS_OBJS)

# Protobuf-generated sources (.cc extension, not caught by the *.cpp wildcard)
PROTO_SRCS = $(SUBNAME)/vector_tile.pb.cc
PROTO_OBJS = obj/vector_tile.pb.o
OBJS += $(PROTO_OBJS)

INCLUDES := -I$(SUBNAME) $(INCLUDES)

.PHONY: test test-no-maps test-dali test-maps test-wms test-wmts test-tiles update-outputs update-schemas check-schemas rpm

# The rules

all: objdir proto $(LIBFILE) templates
debug: all
release: all
profile: all

.PHONY: proto
proto: $(SUBNAME)/vector_tile.pb.h $(SUBNAME)/vector_tile.pb.cc

$(SUBNAME)/vector_tile.pb.cc $(SUBNAME)/vector_tile.pb.h: $(SUBNAME)/vector_tile.proto
	protoc --cpp_out=$(SUBNAME) --proto_path=$(SUBNAME) $<

$(PROTO_OBJS): $(PROTO_SRCS) | objdir
	$(CXX) $(CFLAGS) $(INCLUDES) -Wno-error -c -MD -MF obj/vector_tile.pb.d -MT $@ -o $@ $<

# Ensure proto header is generated before any TU that includes it
$(OBJS): | $(SUBNAME)/vector_tile.pb.h

$(LIBFILE): $(OBJS)
	$(CXX) $(LDFLAGS) -shared -rdynamic -o $(LIBFILE) $(OBJS) $(LIBS)
	@echo Checking $(LIBFILE) for unresolved references
	@if ldd -r $(LIBFILE) 2>&1 | c++filt | grep ^undefined\ symbol | grep -v SmartMet::Engine:: ; \
		then rm -v $(LIBFILE); \
		exit 1; \
	fi

configtest:
	@if [ -x "$$(command -v cfgvalidate)" ]; then cfgvalidate -v test/cnf/wms.conf; fi

jsontest:
	@if [ -e /usr/bin/json_verify ]; then \
	  echo Validating json files ; \
	  for json in $$(find test/dali -name '*.json'); do \
	    echo " -> $$json"; \
	    cat $$json | json_verify -c | grep -v "JSON is valid"; \
	  done; \
	fi

clean:
	rm -f $(LIBFILE)
	rm -rf $(objdir)
	rm -f $(SUBNAME)/vector_tile.pb.h $(SUBNAME)/vector_tile.pb.cc
	find . -name '*~' -exec rm -f {} ';'
	find . -name '*.c2t' -exec rm -f {} ';'
	find . -name '*.d' -exec rm -f {} ';'
	find . -name '.#*' -exec rm -f {} ';'
	$(MAKE) -C test $@


# vector_tile.pb.{h,cc} are protoc output and must never be formatted: clang-format
# sorts their includes, which moves <google/protobuf/port_undef.inc> in among the
# other includes and ahead of port_def.inc, and the file then fails to compile with
# "PROTOBUF_VERSION was previously defined". Regenerate with "make proto" if it happens.
FORMAT_FILES := $(filter-out $(SUBNAME)/vector_tile.pb.h, $(wildcard $(SUBNAME)/*.h)) \
	$(wildcard $(SUBNAME)/*.cpp) \
	$(wildcard $(SUBNAME)/wms/*.h) $(wildcard $(SUBNAME)/wms/*.cpp) \
	$(wildcard $(SUBNAME)/ogc/*.h) $(wildcard $(SUBNAME)/ogc/*.cpp) \
	$(wildcard $(SUBNAME)/wmts/*.h) $(wildcard $(SUBNAME)/wmts/*.cpp) \
	$(wildcard $(SUBNAME)/tiles/*.h) $(wildcard $(SUBNAME)/tiles/*.cpp) \
	$(wildcard test/*.cpp)

format:
	clang-format -i -style=file $(FORMAT_FILES)

install:
	@mkdir -p $(plugindir)
	$(INSTALL_PROG) $(LIBFILE) $(plugindir)/$(LIBFILE)
	@mkdir -p $(datadir)/smartmet/wms
	@list=`ls -1 tmpl/*.c2t`; \
	echo $(INSTALL_DATA) $$list "$(datadir)/smartmet/wms"; \
        $(INSTALL_DATA) $$list "$(datadir)/smartmet/wms";
	@mkdir -p $(datadir)/smartmet/config-schema
	$(INSTALL_DATA) cnf/config-schema.json $(datadir)/smartmet/config-schema/plugins.wms.json

test test-no-maps: configtest
	cd test && make $@

test-dali test-maps test-wms test-wmts test-tiles update-outputs update-schemas check-schemas:
	cd test && make $@

objdir:
	@mkdir -p $(objdir) $(objdir)/wms $(objdir)/ogc $(objdir)/wmts $(objdir)/tiles $(objdir)/gridding $(objdir)/press

rpm: clean $(SPEC).spec
	rm -f $(SPEC).tar.gz # Clean a possible leftover from previous attempt
	tar -czvf $(SPEC).tar.gz --exclude test --exclude docs --exclude-vcs --transform "s,^,$(SPEC)/," *
	rpmbuild -tb $(SPEC).tar.gz
	rm -f $(SPEC).tar.gz

.SUFFIXES: $(SUFFIXES) .cpp

obj/%.o: %.cpp
	$(CXX) $(CFLAGS) $(INCLUDES) -c -MD -MF $(patsubst obj/%.o, obj/%.d, $@) -MT $@ -o $@ $<

obj/wms/%.o: $(SUBNAME)/wms/%.cpp
	$(CXX) $(CFLAGS) $(INCLUDES) -c -MD -MF obj/wms/$*.d -MT $@ -o $@ $<

obj/ogc/%.o: $(SUBNAME)/ogc/%.cpp
	$(CXX) $(CFLAGS) $(INCLUDES) -c -MD -MF obj/ogc/$*.d -MT $@ -o $@ $<

obj/wmts/%.o: $(SUBNAME)/wmts/%.cpp
	$(CXX) $(CFLAGS) $(INCLUDES) -c -MD -MF obj/wmts/$*.d -MT $@ -o $@ $<

obj/tiles/%.o: $(SUBNAME)/tiles/%.cpp
	$(CXX) $(CFLAGS) $(INCLUDES) -c -MD -MF obj/tiles/$*.d -MT $@ -o $@ $<

obj/gridding/%.o: $(SUBNAME)/gridding/%.cpp
	$(CXX) $(CFLAGS) $(INCLUDES) -c -MD -MF obj/gridding/$*.d -MT $@ -o $@ $<

obj/press/%.o: $(SUBNAME)/press/%.cpp
	$(CXX) $(CFLAGS) $(INCLUDES) -c -MD -MF obj/press/$*.d -MT $@ -o $@ $<

templates: $(BYTECODES)

%.c2t:	%.tmpl
	ctpp2c $< $@

# Templates which include others
tmpl/wms_get_capabilities_xml.c2t: tmpl/wms_get_capabilities_layer.tmpl
tmpl/wms_get_capabilities_json.c2t: tmpl/wms_get_capabilities_layer_json.tmpl

-include $(wildcard obj/*.d)
-include $(wildcard obj/wms/*.d)
-include $(wildcard obj/ogc/*.d)
-include $(wildcard obj/wmts/*.d)
-include $(wildcard obj/tiles/*.d)
-include $(wildcard obj/gridding/*.d)
-include $(wildcard obj/press/*.d)
-include obj/vector_tile.pb.d
