# OpenCV 2.1.0 (with bundled FLANN)

- **Upstream**: OpenCV 2.1.0 (`OpenCV-2.1.0.tar.bz2` from SourceForge `opencvlibrary/files/opencv-unix/2.1/OpenCV-2.1.0.tar.bz2`)
- **Archive SHA-256**: `26061fd52ab0ab593c093ff94b5f5c09b956d7deda96b47019ff11932111397f`
- **License**: BSD (`license.txt`)
- **Kept**:
  - `include/opencv/` (public headers)
  - `src/cxcore/`: `_cxcore.h`, `cxalloc.cpp`, `cxarithm.cpp`, `cxarray.cpp`, `cxconvert.cpp`, `cxcopy.cpp`, `cxdatastructs.cpp`, `cxdrawing.cpp`, `cxdxt.cpp`, `cxflann.cpp`, `cxmathfuncs.cpp`, `cxmatmul.cpp`, `cxmatrix.cpp`, `cxstat.cpp`, `cxsystem.cpp`, `cxtables.cpp`
  - `src/cv/`: `_cv.h`, `_cvgeom.h`, `_cvimgproc.h`, `_cvipp.h`, `_cvlist.h`, `cvaccum.cpp`, `cvapprox.cpp`, `cvcolor.cpp`, `cvcontours.cpp`, `cvconvhull.cpp`, `cvderiv.cpp`, `cvfilter.cpp`, `cvimgwarp.cpp`, `cvmatchcontours.cpp`, `cvmoments.cpp`, `cvmorph.cpp`, `cvrotcalipers.cpp`, `cvshapedescr.cpp`, `cvsmooth.cpp`, `cvtables.cpp`, `cvtemplmatch.cpp`, `cvthresh.cpp`, `cvutils.cpp`
  - `3rdparty/flann/` (bundled FLANN library used by `cxflann.cpp`)
  - `license.txt`, `README`
- **Left out**: `apps/`, `data/`, `doc/`, `interfaces/`, `samples/`, `tests/`, `utils/`, `highgui`, `ml`, `cvaux`, unused `src/cv/` and `3rdparty/` modules, CMake build files.
- **Built by**: Welcome Park (`wp/prog/wp`), with PSP2/SNC compatibility glue kept under `wp/`.
