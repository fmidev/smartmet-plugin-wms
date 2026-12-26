PROG = PluginTest

REQUIRES = gdal jsoncpp configpp ctpp2 fmt librsvg libpqxx

include $(or $(PREFIX),$(shell smartbuildcfg --prefix))/share/smartmet/devel/makefile.inc

CFLAGS = -DUNIX -O0 -g $(FLAGS) -Wno-unknown-pragmas

INCLUDES += \
	-I../wms \
	-I/usr/include/smartmet \
	-isystem /usr/include/mysql \
	-isystem /usr/include/oracle/11.2/client64 \
	-isystem /usr/include/soci

LIBS += 

LIBS += $(PREFIX_LDFLAGS) \
	$(REQUIRED_LIBS) \
	-lsmartmet-grid-files \
	-lsmartmet-spine  \
	-lsmartmet-gis \
	-lsmartmet-newbase \
	-lsmartmet-macgyver \
	-lsmartmet-giza \
	-lboost_thread \
	-lboost_filesystem \
	-lboost_regex \
	-lboost_iostreams \
	-lboost_serialization \
	-lbz2 -lz -lpthread -ldl

# The satellite images come from the smartmet-test-data package
SATELLITE_TEST_DATA ?= /usr/share/smartmet/test/data/satellite
export SATELLITE_TEST_DATA

# The tests are run in this many parallel PluginTest processes. Each one takes
# about 3 GB of memory and starts its own server, 3 fits the 16 GB of the
# CircleCI xlarge resource class with a margin. Use 1 to run them serially.
WMS_TEST_SHARDS ?= 3

# Test input groups (resolved at parse time so filter-out works correctly)
ALL_TESTS   := $(wildcard input/*.get)
WMS_TESTS   := $(wildcard input/wms_*.get)
WMTS_TESTS  := $(wildcard input/wmts_*.get)
TILES_TESTS := $(wildcard input/tiles_*.get)

# Tests using real OpenStreetMap data are run only if the data is available,
# see osm/README.md. The data is never packaged.
OSM_DATA_DIR ?= /smartmet/data/osm
FULL_GLOBAL_OSM_ALL_TESTS := $(wildcard input/full_global_osm_*.get)
FULL_GLOBAL_OSM_TESTS := $(if $(wildcard $(OSM_DATA_DIR)/protomaps),$(FULL_GLOBAL_OSM_ALL_TESTS))
ALL_TESTS := $(filter-out $(FULL_GLOBAL_OSM_ALL_TESTS), $(ALL_TESTS)) $(FULL_GLOBAL_OSM_TESTS)

# The map projection tests (map_*) render coastlines in about 140 projections
# and take about 40% of the time of the whole suite. They contour nothing, hence
# test-no-maps is enough for contouring and other data layer changes.
MAP_TESTS   := $(wildcard input/map_*.get)

DALI_TESTS  := $(filter-out $(WMS_TESTS) $(WMTS_TESTS) $(TILES_TESTS) $(MAP_TESTS), $(ALL_TESTS))
NO_MAP_TESTS := $(filter-out $(MAP_TESTS), $(ALL_TESTS))

TEST_PREPARE_TARGETS := \
	templates \
	cnf/authentication.conf \
	cnf/geonames.conf \
	cnf/gis.conf \
	cnf/avi.conf \
	cnf/observation.conf \
	cnf/osm.conf \
	start-valkey-db

PLUGIN_TEST_SRC := PluginTest.cpp
PLUGIN_TEST_OBJS := $(patsubst %.cpp,obj/%.o,$(PLUGIN_TEST_SRC))

TEST_FINISH_TARGETS := stop-valkey-db

# Starts the Redis test database listening only on a Unix socket below /tmp
GRID_TEST_REDIS ?= smartmet-grid-test-redis

TEST_DB_DIR := $(shell pwd)/tmp-geonames-db

ifdef CI
GEONAMES_HOST_EDIT := sed -e 's|"smartmet-test"|"$(TEST_DB_DIR)"|g'
OBSERVATION_CONF_EDIT := sed -e 's|"@IOT_OBS@"|"$(TEST_DB_DIR)"|g'
AVI_CONF_EDIT := sed -e 's|"smartmet-test"|"$(TEST_DB_DIR)"|g'
TEST_PREPARE_TARGETS += geonames-database start-geonames-db
TEST_FINISH_TARGETS += stop-geonames-db
else
GEONAMES_HOST_EDIT := cat
OBSERVATION_CONF_EDIT := sed -e 's|"@IOT_OBS@"|"smartmet-test"|g'
AVI_CONF_EDIT := cat
endif

all: $(PROG)

.PHONY: test-map-clip
test-map-clip: obj/MapClipTest
	./obj/MapClipTest

obj/MapClipTest: MapClipTest.cpp ../wms/AroundGlobe.cpp ../wms/AroundGlobe.h
	@mkdir -p obj
	$(CXX) $(CFLAGS) $(INCLUDES) -o $@ MapClipTest.cpp ../wms/AroundGlobe.cpp $(PREFIX_LDFLAGS) $(REQUIRED_LIBS) $(enginedir)/gis.so -lsmartmet-spine -lsmartmet-gis -lsmartmet-macgyver

test test-maps test-no-maps: test-map-clip

clean:	clean-valkey
	rm -f $(PROG) *~
	rm -f cnf/authentication.conf cnf/geonames.conf cnf/gis.conf cnf/observation.conf cnf/osm.conf
	-if [ -f tmp-geonames-db/postmaster.pid ] ; then $(MAKE) stop-geonames-db; fi
	rm -rf tmp-geonames-db* obj failures tmp

# test runs all the groups (dali, maps, wms, wmts and tiles) in one parallel run,
# since each run starts its own servers. test-no-maps leaves out the map group.
test: TESTS_TO_RUN = $(ALL_TESTS)
test-no-maps: TESTS_TO_RUN = $(NO_MAP_TESTS)

test test-no-maps: $(PROG) $(TEST_PREPARE_TARGETS)
	@rm -f failures/*
	@if ./ParallelTestRunner.sh $(WMS_TEST_SHARDS) $(TESTS_TO_RUN); then \
		ok=true; $(MAKE) $(TEST_FINISH_TARGETS); \
	else \
		ok=false; $(MAKE) $(TEST_FINISH_TARGETS); \
	fi; \
	rm -f wms-access-log; \
	$(MAKE) validate-xml-schemas validate-tiles-schemas validate-openapi check-schemas && $$ok

test-dali: $(PROG) $(TEST_PREPARE_TARGETS)
	@rm -f failures/*
	@if [ -z "$(DALI_TESTS)" ]; then \
		echo "No Dali tests found."; $(MAKE) $(TEST_FINISH_TARGETS); \
	elif ./ParallelTestRunner.sh $(WMS_TEST_SHARDS) $(DALI_TESTS); then \
		$(MAKE) $(TEST_FINISH_TARGETS); \
	else \
		$(MAKE) $(TEST_FINISH_TARGETS); false; \
	fi

test-maps: $(PROG) $(TEST_PREPARE_TARGETS)
	@rm -f failures/*
	@if [ -z "$(MAP_TESTS)" ]; then \
		echo "No map tests found."; $(MAKE) $(TEST_FINISH_TARGETS); \
	elif ./ParallelTestRunner.sh $(WMS_TEST_SHARDS) $(MAP_TESTS); then \
		$(MAKE) $(TEST_FINISH_TARGETS); \
	else \
		$(MAKE) $(TEST_FINISH_TARGETS); false; \
	fi

test-wms: $(PROG) $(TEST_PREPARE_TARGETS)
	@rm -f failures/*
	@if [ -z "$(WMS_TESTS)" ]; then \
		echo "No WMS tests found."; $(MAKE) $(TEST_FINISH_TARGETS); \
	elif ./ParallelTestRunner.sh $(WMS_TEST_SHARDS) $(WMS_TESTS); then \
		ok=true; $(MAKE) $(TEST_FINISH_TARGETS); \
	else \
		ok=false; $(MAKE) $(TEST_FINISH_TARGETS); \
	fi; \
	rm -f wms-access-log; \
	$(MAKE) validate-xml-schemas check-schemas && $${ok:-true}

test-wmts: $(PROG) $(TEST_PREPARE_TARGETS)
	@rm -f failures/*
	@if [ -z "$(WMTS_TESTS)" ]; then \
		echo "No WMTS tests found."; $(MAKE) $(TEST_FINISH_TARGETS); \
	elif ./ParallelTestRunner.sh $(WMS_TEST_SHARDS) $(WMTS_TESTS); then \
		ok=true; $(MAKE) $(TEST_FINISH_TARGETS); \
	else \
		ok=false; $(MAKE) $(TEST_FINISH_TARGETS); \
	fi; \
	$(MAKE) validate-xml-schemas validate-openapi check-schemas && $$ok

test-tiles: $(PROG) $(TEST_PREPARE_TARGETS)
	@rm -f failures/*
	@if [ -z "$(TILES_TESTS)" ]; then \
		echo "No OGC Tiles tests found."; $(MAKE) $(TEST_FINISH_TARGETS); \
	elif ./ParallelTestRunner.sh $(WMS_TEST_SHARDS) $(TILES_TESTS); then \
		ok=true; $(MAKE) $(TEST_FINISH_TARGETS); \
	else \
		ok=false; $(MAKE) $(TEST_FINISH_TARGETS); \
	fi; \
	$(MAKE) validate-tiles-schemas validate-openapi check-schemas && $$ok

# The vendored schemas are refreshed with update-schemas (developer command,
# needs network; the JSON schemas are pinned to a commit in the script).
# check-schemas asks upstream whether the copies are stale and prints a
# WARNING if so; it never fails, is silent offline, and SMARTMET_SCHEMA_CHECK=0
# skips it.
update-schemas:
	@./schemas/update-schemas.sh

check-schemas:
	@./schemas/update-schemas.sh --check

# WMS and WMTS GetCapabilities are validated against the OGC XML schemas
# vendored in schemas/xsd (see the README there). The XML catalog maps the
# schemaLocation URLs to the local copies, so no network access is needed.
# Both the expected outputs and any actual outputs in failures/ are checked;
# a schema violation fails the target. INSPIRE ExtendedCapabilities are
# stripped from the WMS document since its schema is not vendored.
XSD_DIR := schemas/xsd
XSD_WMS := $(XSD_DIR)/wms/1.3.0/capabilities_1_3_0.xsd
XSD_WMTS := $(XSD_DIR)/wmts/1.0/wmtsGetCapabilities_response.xsd
# $(call validate_xsd,file,schema,filter-command)
define validate_xsd
if [ -e $(1) ]; then \
   if $(3) $(1) | XML_CATALOG_FILES=$(XSD_DIR)/catalog.xml xmllint --noout --nonet --schema $(2) - > xmllint.log 2>&1; then \
      echo "$(1): OK ($(notdir $(2)))"; \
   else \
      echo "$(1): FAIL: does not validate against $(2)"; \
      grep -v 'Skipping import\|I/O warning' xmllint.log | head -20; status=1; \
   fi; rm -f xmllint.log; \
fi;
endef
STRIP_INSPIRE := sed '/<inspire_vs:ExtendedCapabilities>/,/<\/inspire_vs:ExtendedCapabilities>/d'
validate-xml-schemas:
	@status=0; \
	$(call validate_xsd,output/wms_getcapabilities.get,$(XSD_WMS),$(STRIP_INSPIRE)) \
	$(call validate_xsd,failures/wms_getcapabilities.get,$(XSD_WMS),$(STRIP_INSPIRE)) \
	$(call validate_xsd,output/wmts_getcapabilities.get,$(XSD_WMTS),cat) \
	$(call validate_xsd,failures/wmts_getcapabilities.get,$(XSD_WMTS),cat) \
	exit $$status

# OGC API - Tiles JSON responses are validated against the OGC API Common Part 2 schemas in
# schemas/ogcapi (see the README there). Both the expected outputs and any
# actual outputs left in failures/ are checked, like the WMS GetCapabilities
# XML above. Add a line per response type as more schemas are vendored.
OGC_SCHEMAS := schemas/ogcapi
validate-tiles-schemas:
	@status=0; \
	files="$(wildcard output/tiles_getcollections.get failures/tiles_getcollections.get)"; \
	if [ -n "$$files" ]; then \
	   ./ValidateJsonSchema.py $(OGC_SCHEMAS)/common-geodata/collections-UAD.yaml $$files || status=1; \
	fi; \
	files="$(wildcard output/tiles_getcollection_*.get failures/tiles_getcollection_*.get)"; \
	if [ -n "$$files" ]; then \
	   ./ValidateJsonSchema.py $(OGC_SCHEMAS)/common-geodata/collectionDesc-UAD.yaml $$files || status=1; \
	fi; \
	exit $$status

# The generated OpenAPI definitions are validated against the OpenAPI 3.1 schema in
# schemas/openapi, and every successful test request must be described by them: an operation
# matches the path, the values are in the enums and all the parameters are declared.
validate-openapi:
	@if command -v python3 >/dev/null; then \
	   python3 validate-openapi.py --ignore input/.testignore \
	     output/tiles_api.get:input:tiles_ \
	     output/wmts_api.get:input:wmts_; \
	 else \
	   echo "python3 not available, skipping OpenAPI validation"; \
	 fi

# Copy actual test outputs from failures/ to output/ to accept them as new expected outputs.
# Workflow: run the tests, inspect failures/, then run this target to accept correct results.
# The expected outputs are rendered on RHEL $(BASE_RHEL). On other platforms a result differing
# from output/ is accepted into output-el<N>/, which TestRunner.sh prefers on that platform,
# and an override equal to output/ is removed.
BASE_RHEL := 8
RHEL := $(shell rpm -E %rhel 2>/dev/null)

update-outputs:
	@if ! ls failures/*.get 2>/dev/null | grep -q .; then \
		echo "No failures to accept."; \
	elif [ -z "$(RHEL)" ] || [ "$(RHEL)" = "$(BASE_RHEL)" ]; then \
		for f in failures/*.get; do \
			cp "$$f" "output/$$(basename $$f)"; \
			echo "Accepted output/$$(basename $$f)"; \
		done; \
	else \
		for f in failures/*.get; do \
			name=$$(basename $$f); \
			if cmp -s "$$f" "output/$$name"; then \
				rm -f "output-el$(RHEL)/$$name"; \
				echo "Same as output/$$name, no override for RHEL $(RHEL)"; \
			else \
				mkdir -p output-el$(RHEL); \
				cp "$$f" "output-el$(RHEL)/$$name"; \
				echo "Accepted output-el$(RHEL)/$$name"; \
			fi; \
		done; \
	fi

geonames-database:
	@-$(MAKE) stop-geonames-db
	rm -rf tmp-geonames-db
	if ! /usr/share/smartmet/test/db/create-local-db.sh $(TEST_DB_DIR) >tmp-geonames-db.log 2>&1 ; then \
	    cat tmp-geonames-db.log; \
	    false; \
	fi

start-geonames-db: geonames-database
	/usr/share/smartmet/test/db/test-db-ctl.sh $(TEST_DB_DIR) start -w

stop-geonames-db:
	-/usr/share/smartmet/test/db/test-db-ctl.sh $(TEST_DB_DIR) stop

start-valkey-db:
	@$(GRID_TEST_REDIS) start

stop-valkey-db:
	@$(GRID_TEST_REDIS) stop

clean-valkey:
	-@$(GRID_TEST_REDIS) stop
	rm -rf cnf/grid

dummy:

cnf/authentication.conf cnf/geonames.conf cnf/gis.conf:
	$(GEONAMES_HOST_EDIT) $@.in >$@

cnf/observation.conf: cnf/observation.conf.in
	$(OBSERVATION_CONF_EDIT) $@.in >$@

cnf/avi.conf: cnf/avi.conf.in
	$(AVI_CONF_EDIT) $@.in >$@

cnf/osm.conf: cnf/osm.conf.in FORCE
	sed -e 's|@OSM_DATA_DIR@|$(OSM_DATA_DIR)|g' $@.in >$@
	@if [ -z "$(FULL_GLOBAL_OSM_TESTS)" ]; then \
	  echo "*** No OSM data in $(OSM_DATA_DIR)/protomaps: the $(words $(FULL_GLOBAL_OSM_ALL_TESTS)) full_global_osm_* tests are skipped (they never run in CI)"; \
	fi

FORCE:

# Run only the tests using OSM data
test-osm: $(PROG) $(TEST_PREPARE_TARGETS)
	@rm -f failures/*
	@if ./ParallelTestRunner.sh $(WMS_TEST_SHARDS) $(wildcard input/osm_*.get input/tiles_osm_*.get input/wms_getmap_osm*.get) $(FULL_GLOBAL_OSM_TESTS); then \
		ok=true; $(MAKE) $(TEST_FINISH_TARGETS); \
	else \
		ok=false; $(MAKE) $(TEST_FINISH_TARGETS); \
	fi; $$ok

templates:
	$(MAKE) -C .. $@

PluginTest : $(PLUGIN_TEST_OBJS)
	$(CXX) $(CFLAGS) $(PLUGIN_TEST_OBJS) -o $@ $(LIBS)

obj/%.o: %.cpp objdir
	$(CXX) -c $(CFLAGS) -MD -MF $(patsubst obj/%.o, obj/%.d, $@) -MT $@ -o $@ $< $(INCLUDES) $(LIBS)

objdir:
	mkdir -p $(objdir)

.PHONY: test-osm FORCE validate-openapi cnf/authentication.conf cnf/geonames.conf cnf/gis.conf cnf/avi.conf cnf/observation.conf dummy \
        test test-no-maps test-dali test-maps test-wms test-wmts test-tiles update-outputs

-include $(wildcard obj/*.d)
