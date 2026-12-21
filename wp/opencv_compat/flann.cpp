/* Sony built OpenCV 2.1.0 / FLANN without C++ exceptions and stripped the
 * unused C API (lines 224-476 of contrib/opencv-2.1.0/3rdparty/flann/flann.cpp).
 * SNC 0.996 emits all non-COMDAT functions of a TU into one .text section, so
 * only the live C++ API is compiled here (plus Sony's 4-arg clustering helper). */
#include <stdexcept>
#include <vector>
#include <string>
#include <typeinfo>
#include <limits>
#include <algorithm>
#include <cmath>
#include <map>
#include <cassert>
#include <cstdio>
#include <cstdlib>
static inline std::runtime_error &_wp_flann_dummy_err()
{
    return *static_cast<std::runtime_error *>(0);
}
#define try if (1)
#define catch(x) if (0) for (x = _wp_flann_dummy_err(); 0; )
#define throw (void)
#define class struct
#define private public
#define protected public
/***********************************************************************
 * Software License Agreement (BSD License)
 *
 * Copyright 2008-2009  Marius Muja (mariusm@cs.ubc.ca). All rights reserved.
 * Copyright 2008-2009  David G. Lowe (lowe@cs.ubc.ca). All rights reserved.
 *
 * THE BSD LICENSE
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 * OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
 * NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *************************************************************************/

#include <stdexcept>
#include <vector>
#include "flann.h"
#include "timer.h"
#include "common.h"
#include "logger.h"
#include "index_testing.h"
#include "saving.h"
#include "object_factory.h"
// index types
#include "kdtree_index.h"
#include "flann_kmeans_index_inline.h"
#include "composite_index.h"
#include "linear_index.h"
#include "flann_autotuned_index.h"

#include <typeinfo>
using namespace std;



#include "flann.h"

#ifdef WIN32
#define EXPORTED extern "C" __declspec(dllexport)
#else
#define EXPORTED extern "C"
#endif


namespace flann
{

typedef ObjectFactory<IndexParams, flann_algorithm_t> ParamsFactory;


#if 0
IndexParams* IndexParams::createFromParameters(const FLANNParameters& p)
{
	IndexParams* params = ParamsFactory::instance().create(p.algorithm);
	params->fromParameters(p);

	return params;
}
#endif

NNIndex* LinearIndexParams::createIndex(const Matrix<float>& dataset) const
{
	return new LinearIndex(dataset, *this);
}


NNIndex* KDTreeIndexParams::createIndex(const Matrix<float>& dataset) const
{
	return new KDTreeIndex(dataset, *this);
}

NNIndex* KMeansIndexParams::createIndex(const Matrix<float>& dataset) const
{
	return new KMeansIndex(dataset, *this);
}


NNIndex* CompositeIndexParams::createIndex(const Matrix<float>& dataset) const
{
	return new CompositeIndex(dataset, *this);
}


NNIndex* AutotunedIndexParams::createIndex(const Matrix<float>& dataset) const
{
	return new AutotunedIndex(dataset, *this);
}


NNIndex* SavedIndexParams::createIndex(const Matrix<float>& dataset) const
{

	FILE* fin = fopen(filename.c_str(), "rb");
	if (fin==NULL) {
		return NULL;
	}
	IndexHeader header = load_header(fin);
	rewind(fin);
	IndexParams* params = ParamsFactory::instance().create(header.index_type);
	NNIndex* nnIndex =  params->createIndex(dataset);
	nnIndex->loadIndex(fin);
	fclose(fin);
	delete params; //?

	return nnIndex;

}

class StaticInit
{
public:
	StaticInit()
	{
		ParamsFactory::instance().register_<LinearIndexParams>(LINEAR);
		ParamsFactory::instance().register_<KDTreeIndexParams>(KDTREE);
		ParamsFactory::instance().register_<KMeansIndexParams>(KMEANS);
		ParamsFactory::instance().register_<CompositeIndexParams>(COMPOSITE);
		ParamsFactory::instance().register_<AutotunedIndexParams>(AUTOTUNED);
		ParamsFactory::instance().register_<SavedIndexParams>(SAVED);
	}
};
StaticInit __init;



Index::Index(const Matrix<float>& dataset, const IndexParams& params)
{
	nnIndex = params.createIndex(dataset);
	nnIndex->buildIndex();
}

Index::~Index()
{
	delete nnIndex;
}


void Index::knnSearch(const Matrix<float>& queries, Matrix<int>& indices, Matrix<float>& dists, int knn, const SearchParams& searchParams)
{
	assert(queries.cols==nnIndex->veclen());
	assert(indices.rows>=queries.rows);
	assert(dists.rows>=queries.rows);
	assert(indices.cols>=knn);
	assert(dists.cols>=knn);


    search_for_neighbors(*nnIndex, queries, indices, dists, searchParams);
}

int Index::radiusSearch(const Matrix<float>& query, Matrix<int> indices, Matrix<float> dists, float radius, const SearchParams& searchParams)
{
	if (query.rows!=1) {
		printf("I can only search one feature at a time for range search\n");
		return -1;
	}
	assert(query.cols==nnIndex->veclen());

	RadiusResultSet resultSet(radius);
	resultSet.init(query.data, query.cols);
	nnIndex->findNeighbors(resultSet,query.data,searchParams);

	// TODO: optimize here
	int* neighbors = resultSet.getNeighbors();
	float* distances = resultSet.getDistances();
	int count_nn = min((long)resultSet.size(), indices.cols);

	assert (dists.cols>=count_nn);

	for (int i=0;i<count_nn;++i) {
		indices[0][i] = neighbors[i];
		dists[0][i] = distances[i];
	}

	return count_nn;
}


#if 0
void Index::save(string filename)
{
	FILE* fout = fopen(filename.c_str(), "wb");
	if (fout==NULL) {
		logger.error("Cannot open file: %s", filename.c_str());
		throw FLANNException("Cannot open file");
	}
	nnIndex->saveIndex(fout);
	fclose(fout);
}

int Index::size() const
{
	return nnIndex->size();
}

int Index::veclen() const
{
	return nnIndex->veclen();
}


int hierarchicalClustering(const Matrix<float>& features, Matrix<float>& centers, const KMeansIndexParams& params)
{
    KMeansIndex kmeans(features, params);
	kmeans.buildIndex();

    int clusterNum = kmeans.getClusterCenters(centers);
	return clusterNum;
}

#endif
} // namespace FLANN
#undef protected
#undef private
#undef class

namespace flann {

static void wpFlannFillClusterIndices(
    const KMeansIndex &kmeans,
    KMeansIndex::KMeansNode node,
    Matrix<int> &indices,
    int clusterIdx)
{
    if (node->childs != NULL) {
        for (int i = 0; i < kmeans.branching; ++i)
            wpFlannFillClusterIndices(kmeans, node->childs[i], indices, clusterIdx);
    } else {
        for (int i = 0; i < node->size; ++i)
            indices[node->indices[i]][0] = clusterIdx;
    }
}

__attribute__((noinline))
static int wpFlannGetClusterCentersWithIndices(
    KMeansIndex &kmeans,
    Matrix<float> &centers,
    Matrix<int> &indices)
{
    int numClusters = centers.rows;
    if (numClusters < 1) {
        (void)FLANNException("Number of clusters must be at least 1");
    }

    float variance = 0.0f;
    KMeansIndex::KMeansNode *clusters =
        new KMeansIndex::KMeansNode[numClusters];
    int clusterCount = kmeans.getMinVarianceClusters(
        kmeans.root, clusters, numClusters, variance);

    for (int i = 0; i < clusterCount; ++i) {
        float *center = clusters[i]->pivot;
        for (int j = 0; j < kmeans.veclen_; ++j)
            centers[i][j] = center[j];
        wpFlannFillClusterIndices(kmeans, clusters[i], indices, i);
    }
    delete[] clusters;
    return clusterCount;
}

int wpFlannHierarchicalClusteringWithIndices(
    const Matrix<float> &features,
    Matrix<float> &centers,
    Matrix<int> &indices,
    const KMeansIndexParams &params)
{
    KMeansIndex kmeans(features, params);
    kmeans.buildIndex();
    return wpFlannGetClusterCentersWithIndices(kmeans, centers, indices);
}

}
