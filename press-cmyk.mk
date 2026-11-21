# Shared by Makefile, test/Makefile and test/unit/Makefile: is CMYK PDF output of press products
# (wms/press/PdfCmyk.cpp, the qpdf based PDF rewriter) built?
#
# It needs qpdf >= 10.3, i.e. RHEL 9 (qpdf 10.3) or RHEL 10 (qpdf 11). RHEL 8 has no usable qpdf;
# there the plugin is built without the PDF rewriter and CMYK PDF requests fail with an error.
# Keep the minimum in sync with the qpdf versions in smartmet-plugin-wms.spec.
#
# Override with WMS_PRESS_CMYK=0 to test the build without it, or WMS_PRESS_CMYK=1 to require it
# (the RPM build does this on RHEL >= 9 so that the feature cannot silently disappear).
WMS_PRESS_QPDF_MIN_VERSION := 10.3
ifndef WMS_PRESS_CMYK
  WMS_PRESS_CMYK := $(shell pkg-config --atleast-version=$(WMS_PRESS_QPDF_MIN_VERSION) libqpdf 2>/dev/null && echo 1 || echo 0)
endif
