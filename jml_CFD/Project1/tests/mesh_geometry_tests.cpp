#include "../mesh.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

namespace
{
bool nearlyEqual(double a, double b, double eps = 1.0e-10)
{
	return std::abs(a - b) <= eps;
}

void expectTrue(bool condition, const char* message)
{
	if (!condition)
	{
		std::cerr << "FAILED: " << message << std::endl;
		std::exit(1);
	}
}

void fillSingleCubeMesh(Mesh& mesh)
{
	mesh.node = {
		{0.0, 0.0, 0.0},
		{1.0, 0.0, 0.0},
		{1.0, 1.0, 0.0},
		{0.0, 1.0, 0.0},
		{0.0, 0.0, 1.0},
		{1.0, 0.0, 1.0},
		{1.0, 1.0, 1.0},
		{0.0, 1.0, 1.0},
	};

	mesh.face = {
		{4, {0, 3, 2, 1}},
		{4, {4, 5, 6, 7}},
		{4, {0, 1, 5, 4}},
		{4, {3, 7, 6, 2}},
		{4, {0, 4, 7, 3}},
		{4, {1, 2, 6, 5}},
	};

	mesh.face_owner = {0, 0, 0, 0, 0, 0};
	mesh.face_neighbour.clear();

	mesh.num_elements = 1;
	mesh.num_faces = 6;
	mesh.num_interior_faces = 0;
	mesh.num_boundary_faces = 6;
	mesh.num_boundary_elements = 6;

	mesh.num_boundary_patchs = 1;
	mesh.Vec_Mesh_boundary_patchs = {
		{"allBoundary", "patch", 6, 0, 0.0}
	};
}
}

int main()
{
	Mesh mesh;
	fillSingleCubeMesh(mesh);
	MeshGeometry geometry;

	geometry.build(mesh);

	expectTrue(mesh.element_faces.size() == 1, "element_faces size");
	expectTrue(mesh.element_faces[0].num_member == 6, "cube has six faces");
	expectTrue(mesh.element_nodes[0].num_member == 8, "cube has eight nodes");
	expectTrue(mesh.node_faces.size() == 8, "node_faces size");

	for (double area : mesh.magSf)
	{
		expectTrue(nearlyEqual(area, 1.0), "each cube face area is one");
	}

	expectTrue(nearlyEqual(mesh.element_volume[0], 1.0), "cube volume is one");
	expectTrue(nearlyEqual(mesh.element_centroids[0].x, 0.5), "cube centroid x");
	expectTrue(nearlyEqual(mesh.element_centroids[0].y, 0.5), "cube centroid y");
	expectTrue(nearlyEqual(mesh.element_centroids[0].z, 0.5), "cube centroid z");
	expectTrue(mesh.boundary_patch_area.size() == 1, "boundary patch area size");
	expectTrue(nearlyEqual(mesh.boundary_patch_area[0], 6.0), "cube boundary area is six");

	std::cout << "MeshGeometry tests passed" << std::endl;
	return 0;
}