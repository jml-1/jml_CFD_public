#pragma once

#include <string>
#include "mesh.h"

class FoamMeshReader
{
public:
	FoamMeshReader();
	explicit FoamMeshReader(std::string case_file_path);

	bool read(Mesh& mesh) const;

	bool readPoints(Mesh& mesh) const;
	bool readFaces(Mesh& mesh) const;
	bool readOwners(Mesh& mesh) const;
	bool readNeighbours(Mesh& mesh) const;
	bool readBoundary(Mesh& mesh) const;

private:
	std::string polyMeshFile(const std::string& file_name) const;

	std::string case_file_path_;
};