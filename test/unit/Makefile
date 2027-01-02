# The CMYK PDF rewriter needs qpdf, sets WMS_PRESS_CMYK
include ../../press-cmyk.mk

PROGS = test_label_placement test_subdivide_gate test_isoline_filter_validation \
        test_smoother_options test_mvt_geometry test_mapboxstyle test_animation_memory \
        test_animation_effects \
        test_empty_layer_hash test_time_intervals test_press_settings test_press_timewindow \
        test_press_aggregation press_aggregate_tool test_press_colour test_press_paths \
        test_press_numberformat test_press_timeformat test_press_table test_press_timetext test_press_textwrap test_press_image \
        test_press_textmeasure test_press_page test_press_condition test_press_customersettings \
        test_press_extreme test_press_localextrema test_press_centres test_press_chart test_press_multisymbol \
        test_press_unicodelayout test_press_pangomeasure test_press_hyphenation \
        test_press_paragraph test_press_blocks test_press_repeat test_press_cellfactor test_press_thinning test_press_isolinelabel \
        test_press_minstroke test_label_zero_sign \
        test_colormap test_tile_matrix test_distance_units test_contour_usage test_precontour_store test_precontour_selection test_precontour_disk_store test_fast_hash test_precontour_queue test_svg_resources \
        test_pictorial test_heatmap_grid
ifeq ($(WMS_PRESS_CMYK),1)
PROGS += press_cmyk_tool test_press_pdfcmyk
endif

CXX      = g++
CXXFLAGS = -std=c++17 -O0 -g -Wall -Wextra \
           -DBOOST_TEST_DYN_LINK \
           -I../../wms \
           -I/usr/include/smartmet

LIBS     = -lboost_unit_test_framework -ljsoncpp $(shell pkg-config --libs icu-i18n icu-uc)

comma := ,

# GDAL lives in a versioned prefix (e.g. /usr/gdal312); discover it the same way
# the shared makefile.inc does. Used by the IsolineFilter validation test, which
# pulls in OGR geometry headers and links the custom GDAL.
GDAL_CONFIG := $(firstword $(wildcard /usr/gdal*/bin/gdal-config) gdal-config)
GDAL_CFLAGS := $(shell $(GDAL_CONFIG) --cflags 2>/dev/null)
GDAL_LIBS   := $(shell $(GDAL_CONFIG) --libs 2>/dev/null)
GDAL_PREFIX := $(shell $(GDAL_CONFIG) --prefix 2>/dev/null)

# libconfig also lives in a versioned prefix (e.g. /usr/libconfig17).
LIBCONFIG_INC := $(firstword $(wildcard /usr/libconfig*/include))
LIBCONFIG_LIB := $(firstword $(wildcard /usr/libconfig*/lib))

LABEL_SRCS = test_label_placement.cpp \
             ../../wms/LabelPlacement.cpp

SUBDIVIDE_SRCS = test_subdivide_gate.cpp

# The validation test exercises the real IsolineFilter::apply(), so it links the
# plugin objects (built by the top-level Makefile) rather than recompiling them
# with their libconfig/etc. include paths.
ISOFILTER_OBJS = ../../obj/IsolineFilter.o ../../obj/BezierFit.o ../../obj/BezierCache.o \
                 ../../obj/JsonTools.o ../../obj/Time.o

.PHONY: all test clean FORCE

# The press objects (and Config.o) are always delegated to the top level Makefile, whose
# dependency files rebuild them when their sources or headers change. Make relinks a test
# only if the object was actually rebuilt.
../../obj/press/%.o: FORCE
	$(MAKE) -C ../.. obj/press/$*.o

../../obj/Config.o: FORCE

all: $(PROGS)

test_label_placement: $(LABEL_SRCS)
	$(CXX) $(CXXFLAGS) -o $@ $^ -lsmartmet-macgyver $(LIBS)

test_subdivide_gate: $(SUBDIVIDE_SRCS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LIBS) -lsmartmet-gis

test_animation_memory: test_animation_memory.cpp
	$(CXX) $(CXXFLAGS) -o $@ $< $(LIBS)

# Animation effects parse their settings with JsonTools, which parses times with Time.o. All
# three are built by the top-level Makefile.
ANIMATIONEFFECTS_OBJS = ../../obj/AnimationEffects.o ../../obj/JsonTools.o ../../obj/Time.o

$(ANIMATIONEFFECTS_OBJS):
	$(MAKE) -C ../.. obj/$(notdir $@)

test_animation_effects: test_animation_effects.cpp $(ANIMATIONEFFECTS_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $< $(ANIMATIONEFFECTS_OBJS) \
	  -lsmartmet-spine -lsmartmet-macgyver -ljsoncpp -lfmt $(LIBS)

# JsonTools and the times it parses
JSONTOOLS_OBJS = ../../obj/JsonTools.o ../../obj/Time.o

test_distance_units: test_distance_units.cpp $(JSONTOOLS_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $< $(JSONTOOLS_OBJS) \
	  -lsmartmet-spine -lsmartmet-macgyver -ljsoncpp -lfmt $(LIBS)

# Smoother::init() parsing only needs Smoother.o + Config.o (Config("") is a
# cheap empty config). Both are built by the top-level Makefile.
SMOOTHER_OBJS = ../../obj/Smoother.o ../../obj/Config.o

$(SMOOTHER_OBJS):
	$(MAKE) -C ../.. obj/$(notdir $@)

test_smoother_options: test_smoother_options.cpp $(SMOOTHER_OBJS)
	$(CXX) $(CXXFLAGS) $(if $(LIBCONFIG_INC),-I$(LIBCONFIG_INC)) -o $@ $< $(SMOOTHER_OBJS) \
	  -lsmartmet-spine -lsmartmet-gis -lsmartmet-macgyver -lsmartmet-newbase \
	  -lsmartmet-trax -ljsoncpp -lfmt -lpqxx \
	  $(if $(LIBCONFIG_LIB),-L$(LIBCONFIG_LIB) -Wl$(comma)-rpath$(comma)$(LIBCONFIG_LIB)) -lconfig++ $(LIBS)

# Build any missing plugin objects via the top-level Makefile.
$(ISOFILTER_OBJS):
	$(MAKE) -C ../.. obj/$(notdir $@)

test_isoline_filter_validation: test_isoline_filter_validation.cpp $(ISOFILTER_OBJS)
	$(CXX) $(CXXFLAGS) $(GDAL_CFLAGS) -o $@ $< $(ISOFILTER_OBJS) \
	  -lsmartmet-gis -lsmartmet-spine -lsmartmet-macgyver -lsmartmet-newbase \
	  $(GDAL_LIBS) -Wl,-rpath,$(GDAL_PREFIX)/lib -ljsoncpp -lfmt $(LIBS)

# The MVT geometry test exercises the real encoder, so it links the plugin
# objects (built by the top-level Makefile) and pulls in OGR + protobuf.
MVT_OBJS = ../../obj/MapboxVectorTile.o ../../obj/vector_tile.pb.o

$(MVT_OBJS):
	$(MAKE) -C ../.. obj/$(notdir $@)

test_mvt_geometry: test_mvt_geometry.cpp $(MVT_OBJS)
	$(CXX) $(CXXFLAGS) $(GDAL_CFLAGS) -o $@ $< $(MVT_OBJS) \
	  -lsmartmet-macgyver $(GDAL_LIBS) -Wl,-rpath,$(GDAL_PREFIX)/lib -lprotobuf $(LIBS)

# The Mapbox style generator only needs MapboxStyle.o + StyleSheet.o (the CSS
# parser it resolves class→colour through). Both are built by the top-level
# Makefile. jsoncpp for the style document, boost_regex for the CSS parser.
MAPBOXSTYLE_OBJS = ../../obj/MapboxStyle.o ../../obj/StyleSheet.o

$(MAPBOXSTYLE_OBJS):
	$(MAKE) -C ../.. obj/$(notdir $@)

test_mapboxstyle: test_mapboxstyle.cpp $(MAPBOXSTYLE_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $< $(MAPBOXSTYLE_OBJS) -ljsoncpp -lboost_regex $(LIBS)

# Only the hash helpers of Hash.h are used; State.h needs the plugin's include paths
test_empty_layer_hash: test_empty_layer_hash.cpp
	$(CXX) $(CXXFLAGS) $(GDAL_CFLAGS) $(if $(LIBCONFIG_INC),-I$(LIBCONFIG_INC)) -o $@ $< \
	  -lsmartmet-spine -lsmartmet-newbase -lsmartmet-gis -lsmartmet-timeseries \
	  -lsmartmet-macgyver -lpqxx $(GDAL_LIBS) -Wl,-rpath,$(GDAL_PREFIX)/lib $(LIBS)

# Time dimension intervals only need TimeDimension.o, built by the top-level Makefile
TIMEDIMENSION_OBJS = ../../obj/ogc/TimeDimension.o

$(TIMEDIMENSION_OBJS):
	$(MAKE) -C ../.. obj/ogc/$(notdir $@)

test_time_intervals: test_time_intervals.cpp $(TIMEDIMENSION_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $< $(TIMEDIMENSION_OBJS) -lsmartmet-macgyver -lfmt $(LIBS)

# Colour maps need only ColorMap.o, built by the top-level Makefile
COLORMAP_OBJS = ../../obj/ColorMap.o

$(COLORMAP_OBJS):
	$(MAKE) -C ../.. obj/$(notdir $@)

test_colormap: test_colormap.cpp $(COLORMAP_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $< $(COLORMAP_OBJS) -lsmartmet-grid-files -lsmartmet-macgyver $(LIBS)

# Tile matrix sets need only TileMatrix.o and AxisOrder.o, built by the top-level Makefile.
# The gis headers need UNIX defined.
TILEMATRIX_OBJS = ../../obj/wmts/TileMatrix.o ../../obj/ogc/AxisOrder.o

$(TILEMATRIX_OBJS): FORCE
	$(MAKE) -C ../.. $(patsubst ../../%,%,$@)

# References to SVG resources are plain string handling
test_svg_resources: test_svg_resources.cpp ../../wms/SvgResources.cpp ../../wms/SvgResources.h
	$(CXX) $(CXXFLAGS) -o $@ test_svg_resources.cpp ../../wms/SvgResources.cpp -lsmartmet-macgyver -lfmt $(LIBS)

test_tile_matrix: test_tile_matrix.cpp $(TILEMATRIX_OBJS)
	$(CXX) $(CXXFLAGS) -DUNIX -o $@ $< $(TILEMATRIX_OBJS) -lsmartmet-gis -lsmartmet-macgyver -lfmt \
	  $(GDAL_LIBS) -Wl,-rpath,$(GDAL_PREFIX)/lib $(LIBS)

# Press settings parsing needs press/Settings.o + Config.o, built by the top-level Makefile
PRESS_SETTINGS_OBJS = ../../obj/press/Settings.o ../../obj/press/Page.o ../../obj/Config.o \
                      ../../obj/press/TimeFormat.o

test_press_settings: test_press_settings.cpp $(PRESS_SETTINGS_OBJS)
	$(CXX) $(CXXFLAGS) $(if $(LIBCONFIG_INC),-I$(LIBCONFIG_INC)) -o $@ $< $(PRESS_SETTINGS_OBJS) \
	  -lsmartmet-spine -lsmartmet-gis -lsmartmet-macgyver -lsmartmet-newbase \
	  -lsmartmet-trax -ljsoncpp -lfmt -lpqxx \
	  $(if $(LIBCONFIG_LIB),-L$(LIBCONFIG_LIB) -Wl$(comma)-rpath$(comma)$(LIBCONFIG_LIB)) -lconfig++ $(LIBS)

# The press zero sign of labels needs Label.o and the press settings objects; Label checks its
# precision with JsonTools
test_label_zero_sign: test_label_zero_sign.cpp ../../obj/Label.o $(JSONTOOLS_OBJS) $(PRESS_SETTINGS_OBJS)
	$(CXX) $(CXXFLAGS) $(if $(LIBCONFIG_INC),-I$(LIBCONFIG_INC)) -o $@ $< ../../obj/Label.o $(JSONTOOLS_OBJS) $(PRESS_SETTINGS_OBJS) \
	  -lsmartmet-spine -lsmartmet-gis -lsmartmet-macgyver -lsmartmet-newbase \
	  -lsmartmet-trax -ljsoncpp -lfmt -lpqxx -lboost_locale \
	  $(if $(LIBCONFIG_LIB),-L$(LIBCONFIG_LIB) -Wl$(comma)-rpath$(comma)$(LIBCONFIG_LIB)) -lconfig++ $(LIBS)

# The contouring usage statistics need ContourUsage.o, and the Options constructors of the
# installed contour engine module
CONTOUR_ENGINE = /usr/share/smartmet/engines/contour.so

../../obj/ContourUsage.o: FORCE
	$(MAKE) -C ../.. obj/ContourUsage.o

test_heatmap_grid: test_heatmap_grid.cpp ../../wms/HeatmapGrid.cpp ../../wms/HeatmapGrid.h
	$(CXX) $(CXXFLAGS) -o $@ $< ../../wms/HeatmapGrid.cpp $(LIBS)

test_contour_usage: test_contour_usage.cpp ../../obj/ContourUsage.o
	$(CXX) $(CXXFLAGS) $(GDAL_CFLAGS) $(if $(LIBCONFIG_INC),-I$(LIBCONFIG_INC)) -o $@ $< \
	  ../../obj/ContourUsage.o $(CONTOUR_ENGINE) -Wl$(comma)-rpath$(comma)$(dir $(CONTOUR_ENGINE)) \
	  -lsmartmet-spine -lsmartmet-trax -lsmartmet-gis -lsmartmet-macgyver -lsmartmet-newbase \
	  -lfmt $(GDAL_LIBS) -Wl,-rpath,$(GDAL_PREFIX)/lib $(LIBS)

../../obj/PrecontourSelection.o: FORCE
	$(MAKE) -C ../.. obj/PrecontourSelection.o

test_precontour_selection: test_precontour_selection.cpp ../../obj/PrecontourSelection.o ../../obj/ContourUsage.o
	$(CXX) $(CXXFLAGS) $(GDAL_CFLAGS) $(if $(LIBCONFIG_INC),-I$(LIBCONFIG_INC)) -o $@ $< \
	  ../../obj/PrecontourSelection.o ../../obj/ContourUsage.o $(CONTOUR_ENGINE) \
	  -Wl$(comma)-rpath$(comma)$(dir $(CONTOUR_ENGINE)) \
	  -lsmartmet-spine -lsmartmet-trax -lsmartmet-gis -lsmartmet-macgyver -lsmartmet-newbase \
	  -lfmt $(GDAL_LIBS) -Wl,-rpath,$(GDAL_PREFIX)/lib $(LIBS)

../../obj/PrecontourQueue.o: FORCE
	$(MAKE) -C ../.. obj/PrecontourQueue.o

test_precontour_queue: test_precontour_queue.cpp ../../obj/PrecontourQueue.o
	$(CXX) $(CXXFLAGS) $(GDAL_CFLAGS) $(if $(LIBCONFIG_INC),-I$(LIBCONFIG_INC)) -o $@ $< \
	  ../../obj/PrecontourQueue.o $(CONTOUR_ENGINE) -Wl$(comma)-rpath$(comma)$(dir $(CONTOUR_ENGINE)) \
	  -lsmartmet-spine -lsmartmet-trax -lsmartmet-gis -lsmartmet-macgyver -lsmartmet-newbase \
	  -lfmt -lpthread $(GDAL_LIBS) -Wl,-rpath,$(GDAL_PREFIX)/lib $(LIBS)

test_precontour_disk_store: test_precontour_disk_store.cpp ../../obj/PrecontourDiskStore.o ../../obj/PrecontourStore.o
	$(CXX) $(CXXFLAGS) $(GDAL_CFLAGS) -o $@ $< ../../obj/PrecontourDiskStore.o ../../obj/PrecontourStore.o \
	  -lsmartmet-macgyver -lfmt -lboost_regex $(GDAL_LIBS) -Wl,-rpath,$(GDAL_PREFIX)/lib $(LIBS)

test_fast_hash: test_fast_hash.cpp ../../wms/FastHash.h
	$(CXX) $(CXXFLAGS) -o $@ $< $(LIBS)

# The drawing code of the pictorial layer has no plugin dependencies, so its sources are
# compiled into the test directly.
PICTORIAL_SRCS = test_pictorial.cpp ../../wms/PictorialPaths.cpp ../../wms/PictorialLattice.cpp \
                 ../../wms/PictorialWaves.cpp ../../wms/PictorialWind.cpp

test_pictorial: $(PICTORIAL_SRCS) $(wildcard ../../wms/Pictorial*.h)
	$(CXX) $(CXXFLAGS) -o $@ $(PICTORIAL_SRCS) -lsmartmet-macgyver -lfmt $(LIBS)

test_precontour_store: test_precontour_store.cpp ../../obj/PrecontourStore.o
	$(CXX) $(CXXFLAGS) $(GDAL_CFLAGS) -o $@ $< ../../obj/PrecontourStore.o \
	  -lsmartmet-macgyver -lfmt $(GDAL_LIBS) -Wl,-rpath,$(GDAL_PREFIX)/lib $(LIBS)

# Press number formatting needs press/NumberFormat.o, built by the top-level Makefile
test_press_numberformat: test_press_numberformat.cpp ../../obj/press/NumberFormat.o ../../obj/press/TimeFormat.o $(JSONTOOLS_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/NumberFormat.o ../../obj/press/TimeFormat.o $(JSONTOOLS_OBJS) \
	  -lsmartmet-spine -lsmartmet-macgyver -ljsoncpp -lfmt $(LIBS)

# Press time formatting needs press/TimeFormat.o, built by the top-level Makefile
test_press_timeformat: test_press_timeformat.cpp ../../obj/press/TimeFormat.o
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/TimeFormat.o -lsmartmet-macgyver -ljsoncpp -lfmt $(LIBS)

# The cell factor needs press/CellEval.o and its helpers. The hashing and settings parts of the
# object are not exercised: their unresolved symbols (and the engines) are ignored.
CELLFACTOR_OBJS = ../../obj/press/CellEval.o ../../obj/press/Aggregation.o \
                  ../../obj/press/TableModel.o ../../obj/press/TimeWindow.o \
                  ../../obj/press/TimeFormat.o ../../obj/press/MultiSymbol.o \
                  ../../obj/press/NumberFormat.o

test_press_cellfactor: test_press_cellfactor.cpp $(CELLFACTOR_OBJS)
	$(CXX) $(CXXFLAGS) $(GDAL_CFLAGS) $(if $(LIBCONFIG_INC),-I$(LIBCONFIG_INC)) -o $@ $< \
	  -Wl$(comma)--unresolved-symbols=ignore-all $(CELLFACTOR_OBJS) \
	  -lsmartmet-spine -lsmartmet-newbase -lsmartmet-gis -lsmartmet-giza \
	  -lsmartmet-trax -lsmartmet-timeseries -lsmartmet-macgyver -lsmartmet-grid-content \
	  -lsmartmet-grid-files -lctpp2 $(if $(LIBCONFIG_LIB),-L$(LIBCONFIG_LIB)) -lconfig++ \
	  -lfmt -lpqxx $(GDAL_LIBS) -Wl,-rpath,$(GDAL_PREFIX)/lib \
	  $(if $(LIBCONFIG_LIB),-Wl$(comma)-rpath$(comma)$(LIBCONFIG_LIB)) $(LIBS)

# Press multisymbol rules need press/MultiSymbol.o, built by the top-level Makefile
# Press block helpers need press/Blocks.o, built by the top-level Makefile, which reads lengths
# with JsonTools
test_press_blocks: test_press_blocks.cpp ../../obj/press/Blocks.o $(JSONTOOLS_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/Blocks.o $(JSONTOOLS_OBJS) \
	  -lsmartmet-spine -lsmartmet-macgyver -ljsoncpp -lfmt $(LIBS)

test_press_repeat: test_press_repeat.cpp ../../obj/press/Repeat.o
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/Repeat.o -lsmartmet-macgyver -ljsoncpp -lfmt $(LIBS)

test_press_multisymbol: test_press_multisymbol.cpp ../../obj/press/MultiSymbol.o
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/MultiSymbol.o -lsmartmet-macgyver -ljsoncpp -lfmt $(LIBS)

# Press table model needs press/TableModel.o and press/TimeWindow.o, built by the top-level Makefile
test_press_table: test_press_table.cpp ../../obj/press/TableModel.o ../../obj/press/TimeWindow.o \
                  ../../obj/press/TimeFormat.o
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/TableModel.o ../../obj/press/TimeWindow.o \
	  ../../obj/press/TimeFormat.o \
	  -lsmartmet-newbase -lsmartmet-macgyver -lfmt $(LIBS)

# The sunrise, sunset and valid time helpers are inline in TimeTextLayer.h, which needs the
# plugin include paths; the valid time uses localToUtc from press/TableModel.o
test_press_timetext: test_press_timetext.cpp ../../wms/press/TimeTextLayer.h \
                     ../../obj/press/TableModel.o ../../obj/press/TimeWindow.o \
                     ../../obj/press/TimeFormat.o
	$(CXX) $(CXXFLAGS) $(GDAL_CFLAGS) $(if $(LIBCONFIG_INC),-I$(LIBCONFIG_INC)) -o $@ $< \
	  ../../obj/press/TableModel.o ../../obj/press/TimeWindow.o ../../obj/press/TimeFormat.o -lfmt \
	  -lsmartmet-spine -lsmartmet-newbase -lsmartmet-gis -lsmartmet-timeseries \
	  -lsmartmet-macgyver -lpqxx $(GDAL_LIBS) -Wl,-rpath,$(GDAL_PREFIX)/lib $(LIBS)

# The viewBox parsing and transform of the image layer are inline in ImageLayer.h
test_press_image: test_press_image.cpp ../../wms/press/ImageLayer.h
	$(CXX) $(CXXFLAGS) $(GDAL_CFLAGS) $(if $(LIBCONFIG_INC),-I$(LIBCONFIG_INC)) -o $@ $< \
	  -lsmartmet-spine -lsmartmet-newbase -lsmartmet-gis -lsmartmet-timeseries \
	  -lsmartmet-macgyver -lfmt -lpqxx $(GDAL_LIBS) -Wl,-rpath,$(GDAL_PREFIX)/lib $(LIBS)

# Press conditions need press/Condition.o, press/CustomerSettings.o and press/Settings.o (productDay)
PRESS_CONDITION_OBJS = ../../obj/press/Condition.o ../../obj/press/CustomerSettings.o

test_press_condition: test_press_condition.cpp $(PRESS_CONDITION_OBJS) $(PRESS_SETTINGS_OBJS)
	$(CXX) $(CXXFLAGS) $(if $(LIBCONFIG_INC),-I$(LIBCONFIG_INC)) -o $@ $< \
	  $(PRESS_CONDITION_OBJS) $(PRESS_SETTINGS_OBJS) \
	  -lsmartmet-spine -lsmartmet-gis -lsmartmet-macgyver -lsmartmet-newbase \
	  -lsmartmet-trax -ljsoncpp -lfmt -lpqxx \
	  $(if $(LIBCONFIG_LIB),-L$(LIBCONFIG_LIB) -Wl$(comma)-rpath$(comma)$(LIBCONFIG_LIB)) -lconfig++ $(LIBS)

test_press_customersettings: test_press_customersettings.cpp $(PRESS_CONDITION_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $< $(PRESS_CONDITION_OBJS) -lsmartmet-macgyver -ljsoncpp -lfmt $(LIBS)

# Press text wrapping needs press/TextWrap.o, built by the top-level Makefile
# Press font size parsing and cairo text measuring need press/TextMeasure.o
CAIRO_CFLAGS := $(shell pkg-config --cflags cairo)
CAIRO_LIBS := $(shell pkg-config --libs cairo)
test_press_textmeasure: test_press_textmeasure.cpp ../../obj/press/TextMeasure.o
	$(CXX) $(CXXFLAGS) $(CAIRO_CFLAGS) -o $@ $< ../../obj/press/TextMeasure.o \
	  $(CAIRO_LIBS) -lsmartmet-macgyver -lfmt $(LIBS)

# Press page geometry and PDF need press/Page.o and press/PagePdf.o, built by the top-level
# Makefile
RSVG_LIBS := $(shell pkg-config --libs librsvg-2.0 cairo)
test_press_page: test_press_page.cpp ../../obj/press/Page.o ../../obj/press/PagePdf.o
	$(CXX) $(CXXFLAGS) $(CAIRO_CFLAGS) -o $@ $< ../../obj/press/Page.o ../../obj/press/PagePdf.o \
	  $(RSVG_LIBS) -lsmartmet-macgyver -ljsoncpp -lfmt $(LIBS)

# Press extreme selection and text need press/ExtremeText.o, press/NumberFormat.o and
# press/TimeFormat.o and press/TableModel.o (class rules), built by the top-level Makefile
PRESS_EXTREME_OBJS = ../../obj/press/ExtremeText.o ../../obj/press/NumberFormat.o \
                     ../../obj/press/TimeFormat.o ../../obj/press/TableModel.o \
                     ../../obj/press/TimeWindow.o $(JSONTOOLS_OBJS)

test_press_extreme: test_press_extreme.cpp $(PRESS_EXTREME_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $< $(PRESS_EXTREME_OBJS) \
	  -lsmartmet-spine -lsmartmet-newbase -lsmartmet-macgyver -ljsoncpp -lfmt $(LIBS)

test_press_minstroke: test_press_minstroke.cpp ../../obj/press/MinStroke.o
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/MinStroke.o -lsmartmet-macgyver -lfmt $(LIBS)

test_press_thinning: test_press_thinning.cpp ../../obj/press/PointThinning.o
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/PointThinning.o \
	  -lsmartmet-newbase -lsmartmet-macgyver -lfmt $(LIBS)

test_press_isolinelabel: test_press_isolinelabel.cpp ../../obj/press/IsolineLabel.o
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/IsolineLabel.o \
	  -lsmartmet-newbase -lsmartmet-macgyver -lfmt $(LIBS)

test_press_localextrema: test_press_localextrema.cpp ../../obj/press/LocalExtrema.o
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/LocalExtrema.o \
	  -lsmartmet-newbase -lsmartmet-macgyver -lfmt $(LIBS)

test_press_centres: test_press_centres.cpp ../../obj/press/PressureCentres.o
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/PressureCentres.o \
	  -lsmartmet-macgyver -lfmt $(LIBS)

# Press chart axes, polylines, period and observation days need press/ChartModel.o and
# press/ChartObservations.o (and the title formats press/TimeFormat.o), built by the top-level
# Makefile
test_press_chart: test_press_chart.cpp ../../obj/press/ChartModel.o ../../obj/press/ChartObservations.o ../../obj/press/TimeFormat.o
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/ChartModel.o ../../obj/press/ChartObservations.o ../../obj/press/TimeFormat.o -lsmartmet-timeseries -lsmartmet-spine -lsmartmet-macgyver -lfmt $(LIBS)

# Press unicode text layout (ICU breaks, bidi) needs press/UnicodeLayout.o, press/TimeFormat.o,
# press/ParagraphFitter.o and press/Hyphenation.o
test_press_unicodelayout: test_press_unicodelayout.cpp ../../obj/press/UnicodeLayout.o ../../obj/press/TimeFormat.o ../../obj/press/ParagraphFitter.o ../../obj/press/Hyphenation.o
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/UnicodeLayout.o ../../obj/press/TimeFormat.o ../../obj/press/ParagraphFitter.o ../../obj/press/Hyphenation.o -lsmartmet-macgyver -ljsoncpp -lfmt $(LIBS)

# Press pango measuring (and the layout widths checked with it) needs press/PangoMeasure.o,
# press/UnicodeLayout.o and press/TimeFormat.o
PANGO_CFLAGS := $(shell pkg-config --cflags pangocairo)
PANGO_LIBS := $(shell pkg-config --libs pangocairo)
test_press_pangomeasure: test_press_pangomeasure.cpp ../../obj/press/PangoMeasure.o ../../obj/press/UnicodeLayout.o ../../obj/press/TimeFormat.o ../../obj/press/ParagraphFitter.o ../../obj/press/Hyphenation.o
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/PangoMeasure.o ../../obj/press/UnicodeLayout.o ../../obj/press/TimeFormat.o ../../obj/press/ParagraphFitter.o ../../obj/press/Hyphenation.o $(PANGO_LIBS) -lsmartmet-macgyver -lfmt -lpthread $(LIBS)

test_press_textwrap: test_press_textwrap.cpp ../../obj/press/TextWrap.o
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/TextWrap.o $(LIBS)

# Press qdpress hyphenation needs press/Hyphenation.o
test_press_hyphenation: test_press_hyphenation.cpp ../../obj/press/Hyphenation.o
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/Hyphenation.o -lsmartmet-macgyver -lfmt $(LIBS)

# Press polygon spans and the paragraph fitter need press/ShapeSpans.o, press/ParagraphFitter.o,
# press/Hyphenation.o and press/TextWrap.o
test_press_paragraph: test_press_paragraph.cpp ../../obj/press/ShapeSpans.o ../../obj/press/ParagraphFitter.o ../../obj/press/Hyphenation.o ../../obj/press/TextWrap.o
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/ShapeSpans.o ../../obj/press/ParagraphFitter.o ../../obj/press/Hyphenation.o ../../obj/press/TextWrap.o -lsmartmet-macgyver -lfmt $(LIBS)

# Press time windows only need press/TimeWindow.o, built by the top-level Makefile
test_press_timewindow: test_press_timewindow.cpp ../../obj/press/TimeWindow.o
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/TimeWindow.o -lsmartmet-macgyver -lfmt $(LIBS)

# Press aggregation needs press/Aggregation.o, built by the top-level Makefile
test_press_aggregation: test_press_aggregation.cpp ../../obj/press/Aggregation.o press/SyntheticData.h
	$(CXX) $(CXXFLAGS) -I. -o $@ $< ../../obj/press/Aggregation.o \
	  -lsmartmet-newbase -lsmartmet-macgyver -lfmt $(LIBS)

# Press colour converter needs press/ColourConverter.o and lcms2
test_press_colour: test_press_colour.cpp ../../obj/press/ColourConverter.o
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/ColourConverter.o \
	  -lsmartmet-macgyver -ljsoncpp -llcms2 -lfmt $(LIBS)

# PDF RGB to CMYK rewriter needs press/PdfCmyk.o + press/ColourConverter.o, qpdf and lcms2.
# The fixtures are rendered with giza (cairo) like the plugin does.
QPDF_CFLAGS := $(shell pkg-config --cflags libqpdf 2>/dev/null)
QPDF_LIBS   := $(or $(shell pkg-config --libs libqpdf 2>/dev/null),-lqpdf)

test_press_pdfcmyk: test_press_pdfcmyk.cpp ../../obj/press/PdfCmyk.o ../../obj/press/ColourConverter.o
	$(CXX) $(CXXFLAGS) $(QPDF_CFLAGS) -DPOINTERHOLDER_TRANSITION=4 -o $@ $< \
	  ../../obj/press/PdfCmyk.o ../../obj/press/ColourConverter.o \
	  -lsmartmet-giza -lsmartmet-macgyver -ljsoncpp -llcms2 $(QPDF_LIBS) -lfmt $(LIBS)

# Press path resolution needs press/ConverterCache.o and press/ColourConverter.o
test_press_paths: test_press_paths.cpp ../../obj/press/ConverterCache.o ../../obj/press/ColourConverter.o
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/ConverterCache.o ../../obj/press/ColourConverter.o \
	  -lsmartmet-macgyver -ljsoncpp -llcms2 -lfmt $(LIBS)

# CLI over the press aggregation code for the qdpress parity harness
# (kept with the private press material). Built with the tests, not run by them.
press_aggregate_tool: press_aggregate_tool.cpp ../../obj/press/TimeWindow.o ../../obj/press/Aggregation.o
	$(CXX) $(CXXFLAGS) -o $@ $< ../../obj/press/TimeWindow.o ../../obj/press/Aggregation.o \
	  -lsmartmet-newbase -lsmartmet-macgyver -ljsoncpp -lfmt $(LIBS)

# CLI: SVG to CMYK PDF with a palette and ICC profile, for CMYK proofs of real press maps
press_cmyk_tool: press_cmyk_tool.cpp ../../obj/press/PdfCmyk.o ../../obj/press/ColourConverter.o
	$(CXX) $(CXXFLAGS) $(QPDF_CFLAGS) -DPOINTERHOLDER_TRANSITION=4 -o $@ $< \
	  ../../obj/press/PdfCmyk.o ../../obj/press/ColourConverter.o \
	  -lsmartmet-giza -lsmartmet-macgyver -ljsoncpp -llcms2 $(QPDF_LIBS) -lfmt $(LIBS)

test: $(PROGS)
	./test_label_placement --log_level=message
	./test_subdivide_gate --log_level=message
	./test_isoline_filter_validation --log_level=message
	./test_smoother_options --log_level=message
	./test_mvt_geometry --log_level=message
	./test_mapboxstyle --log_level=message
	./test_empty_layer_hash --log_level=message
	./test_animation_effects --log_level=message
	./test_time_intervals --log_level=message
	./test_colormap --log_level=message
	./test_contour_usage --log_level=message
	./test_heatmap_grid --log_level=message
	./test_precontour_store --log_level=message
	./test_precontour_selection --log_level=message
	./test_precontour_disk_store --log_level=message
	./test_precontour_queue --log_level=message
	./test_fast_hash --log_level=message
	./test_tile_matrix --log_level=message
	./test_svg_resources --log_level=message
	./test_pictorial --log_level=message
	./test_distance_units --log_level=message
	./test_press_settings --log_level=message
	./test_label_zero_sign --log_level=message
	./test_press_timewindow --log_level=message
	./test_press_aggregation --log_level=message
	./test_press_colour --log_level=message
	./test_press_paths --log_level=message
	./test_press_numberformat --log_level=message
	./test_press_timeformat --log_level=message
	./test_press_table --log_level=message
	./test_press_timetext --log_level=message
	./test_press_textwrap --log_level=message
	./test_press_hyphenation --log_level=message
	./test_press_paragraph --log_level=message
	./test_press_unicodelayout --log_level=message
	./test_press_pangomeasure --log_level=message
	./test_press_image --log_level=message
	./test_press_textmeasure --log_level=message
	./test_press_page --log_level=message
	./test_press_condition --log_level=message
	./test_press_customersettings --log_level=message
	./test_press_extreme --log_level=message
	./test_press_localextrema --log_level=message
	./test_press_centres --log_level=message
	./test_press_chart --log_level=message
	./test_press_multisymbol --log_level=message
	./test_press_blocks --log_level=message
	./test_press_repeat --log_level=message
	./test_press_cellfactor --log_level=message
	./test_press_thinning --log_level=message
	./test_press_isolinelabel --log_level=message
	./test_press_minstroke --log_level=message
ifeq ($(WMS_PRESS_CMYK),1)
	./test_press_pdfcmyk --log_level=message
else
	@echo "*** CMYK PDF support off (needs qpdf >= $(WMS_PRESS_QPDF_MIN_VERSION)): test_press_pdfcmyk skipped"
endif

clean:
	rm -f $(PROGS) press_cmyk_tool test_press_pdfcmyk
