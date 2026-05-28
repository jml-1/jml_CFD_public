#include "foam_mesh_reader.h"
#include "static.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <string>
#include <utility>

namespace
{
bool skipFoamHeader(std::ifstream& file)
{
	std::string line;
	while (std::getline(file, line))
	{
		if (line.find("// * * *") != std::string::npos)
		{
			return true;
		}
	}
	return false;
}

void trimSemicolon(std::string& text)
{
	if (!text.empty() && text.back() == ';')
	{
		text.pop_back();
	}
}
}

FoamMeshReader::FoamMeshReader()
	: case_file_path_(StaticClass::case_file_path)
{
}

FoamMeshReader::FoamMeshReader(std::string case_file_path)
	: case_file_path_(std::move(case_file_path))
{
}

std::string FoamMeshReader::polyMeshFile(const std::string& file_name) const
{
	return case_file_path_ + "\\constant\\polyMesh\\" + file_name;
}

bool FoamMeshReader::read(Mesh& mesh) const
{
	return readPoints(mesh)
		&& readFaces(mesh)
		&& readOwners(mesh)
		&& readNeighbours(mesh)
		&& readBoundary(mesh);
}

bool FoamMeshReader::readPoints(Mesh& mesh) const
{
	std::ifstream points_file(polyMeshFile("points"));
	if (!points_file.is_open())
	{
		std::cout << "Cannot open 'points' file, please check the path" << std::endl;
		return false;
	}

	if (!skipFoamHeader(points_file))
	{
		std::cout << "Invalid OpenFOAM points file header" << std::endl;
		return false;
	}

	int num_points = 0;
	points_file >> num_points;
	if (num_points < 0)
	{
		std::cout << "Invalid points count" << std::endl;
		return false;
	}

	mesh.node.assign(num_points, Mesh::node_xyz{});

	char list_begin = '\0';
	points_file >> list_begin;
	if (list_begin != '(')
	{
		std::cout << "Invalid points list begin" << std::endl;
		return false;
	}

	for (int i = 0; i < num_points; ++i)
	{
		char c1 = '\0';
		char c2 = '\0';
		if (!(points_file >> c1 >> mesh.node[i].x >> mesh.node[i].y >> mesh.node[i].z >> c2))
		{
			std::cout << "Failed to read point coordinate" << std::endl;
			return false;
		}
	}

	std::cout << "num_points = " << num_points << std::endl;
	return true;
}

bool FoamMeshReader::readFaces(Mesh& mesh) const
{
	std::ifstream faces_file(polyMeshFile("faces"));
	if (!faces_file.is_open())
	{
		std::cout << "Cannot open 'faces' file, please check the path" << std::endl;
		return false;
	}

	if (!skipFoamHeader(faces_file))
	{
		std::cout << "Invalid OpenFOAM faces file header" << std::endl;
		return false;
	}

	int num_faces = 0;
	faces_file >> num_faces;
	if (num_faces < 0)
	{
		std::cout << "Invalid faces count" << std::endl;
		return false;
	}

	mesh.num_faces = num_faces;
	mesh.face.assign(num_faces, Mesh::face_node{});

	char list_begin = '\0';
	faces_file >> list_begin;
	if (list_begin != '(')
	{
		std::cout << "Invalid faces list begin" << std::endl;
		return false;
	}

	for (int i = 0; i < num_faces; ++i)
	{
		int face_node_count = 0;
		faces_file >> face_node_count;
		if (face_node_count <= 0)
		{
			std::cout << "Invalid face node count" << std::endl;
			return false;
		}

		mesh.face[i].num_nodes = face_node_count;
		mesh.face[i].member_array.clear();
		mesh.face[i].member_array.reserve(face_node_count);

		char c1 = '\0';
		char c2 = '\0';
		faces_file >> c1;
		for (int j = 0; j < face_node_count; ++j)
		{
			int node_id = -1;
			faces_file >> node_id;
			mesh.face[i].member_array.push_back(node_id);
		}
		faces_file >> c2;
	}

	std::cout << "num_Faces = " << num_faces << std::endl;
	return true;
}

bool FoamMeshReader::readOwners(Mesh& mesh) const
{
	std::ifstream owner_file(polyMeshFile("owner"));
	if (!owner_file.is_open())
	{
		std::cout << "Cannot open 'owner' file, please check the path" << std::endl;
		return false;
	}

	if (!skipFoamHeader(owner_file))
	{
		std::cout << "Invalid OpenFOAM owner file header" << std::endl;
		return false;
	}

	owner_file >> mesh.num_faces;
	if (mesh.num_faces < 0)
	{
		std::cout << "Invalid owner count" << std::endl;
		return false;
	}

	mesh.face_owner.assign(mesh.num_faces, 0);

	char list_begin = '\0';
	owner_file >> list_begin;
	if (list_begin != '(')
	{
		std::cout << "Invalid owner list begin" << std::endl;
		return false;
	}

	for (int i = 0; i < mesh.num_faces; ++i)
	{
		owner_file >> mesh.face_owner[i];
	}

	return true;
}

bool FoamMeshReader::readNeighbours(Mesh& mesh) const
{
	std::ifstream neighbours_file(polyMeshFile("neighbour"));
	if (!neighbours_file.is_open())
	{
		std::cout << "Cannot open 'neighbour' file, please check the path" << std::endl;
		return false;
	}

	if (!skipFoamHeader(neighbours_file))
	{
		std::cout << "Invalid OpenFOAM neighbour file header" << std::endl;
		return false;
	}

	neighbours_file >> mesh.num_interior_faces;
	if (mesh.num_interior_faces < 0)
	{
		std::cout << "Invalid neighbour count" << std::endl;
		return false;
	}

	mesh.face_neighbour.assign(mesh.num_interior_faces, 0);

	char list_begin = '\0';
	neighbours_file >> list_begin;
	if (list_begin != '(')
	{
		std::cout << "Invalid neighbour list begin" << std::endl;
		return false;
	}

	int max_element_id = -1;
	for (int owner : mesh.face_owner)
	{
		max_element_id = std::max(max_element_id, owner);
	}

	for (int i = 0; i < mesh.num_interior_faces; ++i)
	{
		neighbours_file >> mesh.face_neighbour[i];
		max_element_id = std::max(max_element_id, mesh.face_neighbour[i]);
	}

	mesh.num_elements = max_element_id + 1;
	mesh.num_boundary_faces = mesh.num_faces - mesh.num_interior_faces;
	mesh.num_boundary_elements = mesh.num_boundary_faces;

	std::cout << "interior num_faces = " << mesh.num_interior_faces << std::endl;
	return true;
}

bool FoamMeshReader::readBoundary(Mesh& mesh) const
{
	std::ifstream boundary_file(polyMeshFile("boundary"));
	if (!boundary_file.is_open())
	{
		std::cout << "Cannot open 'polyMesh\\boundary', please check the file path" << std::endl;
		return false;
	}

	if (!skipFoamHeader(boundary_file))
	{
		std::cout << "Invalid OpenFOAM boundary file header" << std::endl;
		return false;
	}

	int num_boundary_patchs = 0;
	boundary_file >> num_boundary_patchs;
	if (num_boundary_patchs < 0)
	{
		std::cout << "Invalid boundary patch count" << std::endl;
		return false;
	}

	mesh.num_boundary_patchs = num_boundary_patchs;
	mesh.Vec_Mesh_boundary_patchs.assign(num_boundary_patchs, Mesh::boundary_patch_struct{});

	char list_begin = '\0';
	boundary_file >> list_begin;
	if (list_begin != '(')
	{
		std::cout << "Invalid boundary list begin" << std::endl;
		return false;
	}

	for (int i = 0; i < num_boundary_patchs; ++i)
	{
		auto& patch = mesh.Vec_Mesh_boundary_patchs[i];
		boundary_file >> patch.name;

		std::string token;
		boundary_file >> token;
		if (token != "{")
		{
			std::cout << "Invalid boundary patch block" << std::endl;
			return false;
		}

		while (boundary_file >> token)
		{
			if (token == "}")
			{
				break;
			}

			if (token == "type")
			{
				boundary_file >> patch.type;
				trimSemicolon(patch.type);
			}
			else if (token == "nFaces")
			{
				boundary_file >> patch.num_bdy_patch_faces;
			}
			else if (token == "startFace")
			{
				boundary_file >> patch.start_bdy_patch_face_Index;
			}
		}

		std::cout << "Meshboundary_file.name = " << patch.name << std::endl;
		std::cout << "Meshboundary_file.type = " << patch.type << std::endl;
		std::cout << "Meshboundary_file.nFaces = " << patch.num_bdy_patch_faces << std::endl;
		std::cout << "Meshboundary_file.start_Faces = " << patch.start_bdy_patch_face_Index << std::endl;
	}

	return true;
}