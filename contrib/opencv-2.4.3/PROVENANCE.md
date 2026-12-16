# OpenCV 2.4.3

- **Upstream**: OpenCV 2.4.3 (`https://github.com/opencv/opencv/archive/refs/tags/2.4.3.tar.gz`)
- **Archive SHA-256**: `99786101446911cbb0c01761364c7c5eabd6a5df4f35cf88388dbec9bbd998c3`
- **License**: BSD (`license.txt`)
- **Kept**:
  - `include/` (C compatibility headers)
  - `modules/core/`: `include/` and `src/` (`precomp.hpp`, `alloc.cpp`, `arithm.cpp`, `array.cpp`, `convert.cpp`, `copy.cpp`, `datastructs.cpp`, `gpumat.cpp`, `lapack.cpp`, `mathfuncs.cpp`, `matmul.cpp`, `matop.cpp`, `matrix.cpp`, `parallel.cpp`, `stat.cpp`, `system.cpp`, `tables.cpp`)
  - `modules/imgproc/`: `include/` and `src/` (`precomp.hpp`, `_geom.h`, `_list.h`, `gcgraph.hpp`, `color.cpp`, `deriv.cpp`, `distransform.cpp`, `filter.cpp`, `floodfill.cpp`, `imgwarp.cpp`, `morph.cpp`, `pyramids.cpp`, `smooth.cpp`, `tables.cpp`, `thresh.cpp`, `utils.cpp`)
  - `modules/stitching/`: `include/` and `src/` (`precomp.hpp`, `autocalib.cpp`, `blenders.cpp`, `camera.cpp`, `exposure_compensate.cpp`, `matchers.cpp`, `motion_estimators.cpp`, `seam_finders.cpp`, `util.cpp`, `warpers.cpp`)
  - `modules/features2d/include/`, `modules/flann/include/`, `modules/calib3d/include/`, `modules/calib3d/src/calibration.cpp`
  - `license.txt`, `README`
- **Left out**: `apps/`, `data/`, `doc/`, `samples/`, `android/`, `ios/`, `3rdparty/`, `cmake/`, unused modules (`highgui`, `ml`, `gpu`, `ocl`, `video`, `objdetect`, etc.).
- **Built by**: Panorama Camera stitcher (`vsh/app/panorama/stitch`), with PSP2/SNC compatibility glue and Sony deltas kept under `vsh/app/panorama/stitch/`.
