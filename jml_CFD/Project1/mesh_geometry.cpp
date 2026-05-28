#include "mesh.h"

#include <algorithm>
#include <cmath>

namespace
{
constexpr double small = 1.0e-24;

Mesh::Vec_xyz crossVector(const Mesh::Vec_xyz& p1, const Mesh::Vec_xyz& p2)
{
	Mesh::Vec_xyz p3;
	p3.x = p1.y * p2.z - p1.z * p2.y;
	p3.y = p1.z * p2.x - p1.x * p2.z;
	p3.z = p1.x * p2.y - p1.y * p2.x;
	return p3;
}

double dotVector(const Mesh::Vec_xyz& p1, const Mesh::Vec_xyz& p2)
{
	return p1.x * p2.x + p1.y * p2.y + p1.z * p2.z;
}

double normVector(const Mesh::Vec_xyz& p)
{
	return std::sqrt(dotVector(p, p));
}

Mesh::Vec_xyz unitVector(const Mesh::Vec_xyz& sf)
{
	Mesh::Vec_xyz n;
	const double norm = normVector(sf);
	if (norm <= 1.0e-30)
	{
		return n;
	}

	n.x = sf.x / norm;
	n.y = sf.y / norm;
	n.z = sf.z / norm;
	return n;
}
}

void MeshGeometry::build(Mesh& mesh) const
{
	buildElementConnectivity(mesh);
	buildNodeConnectivity(mesh);
	computeFaceGeometry(mesh);
	computeElementGeometry(mesh);
	computeFaceInterpolationAndWallDistance(mesh);
	computeBoundaryPatchArea(mesh);
	checkCavityIfNeedPref(mesh);
}

void MeshGeometry::buildElementConnectivity(Mesh& mesh) const
{
	const int num_elements = mesh.num_elements;
	const int num_faces = mesh.num_faces;
	const int num_interior_faces = mesh.num_interior_faces;

	mesh.element_nodes.assign(num_elements, Mesh::mesh_struct_{});
	mesh.element_faces.assign(num_elements, Mesh::mesh_struct_{});
	mesh.element_neighbours.assign(num_elements, Mesh::mesh_struct_{});

	const auto& face_owner = mesh.face_owner;
	const auto& face_neighbour = mesh.face_neighbour;

	for (int i = 0; i < num_interior_faces; ++i)//遍历内部面
	{
		const int owner = face_owner[i];
		const int neighbour = face_neighbour[i];

		mesh.element_neighbours[owner].member_array.push_back(neighbour);
		mesh.element_neighbours[owner].num_member += 1;

		mesh.element_neighbours[neighbour].member_array.push_back(owner);
		mesh.element_neighbours[neighbour].num_member += 1;

		mesh.element_faces[owner].member_array.push_back(i);
		mesh.element_faces[owner].num_member += 1;

		mesh.element_faces[neighbour].member_array.push_back(i);
		mesh.element_faces[neighbour].num_member += 1;
	}

	for (int i = num_interior_faces; i < num_faces; ++i)//遍历边界面
	{
		const int owner = face_owner[i];
		mesh.element_faces[owner].member_array.push_back(i);
		mesh.element_faces[owner].num_member += 1;
	}

	for (int i = 0; i < num_elements; ++i)
	{
		for (int j = 0; j < mesh.element_faces[i].num_member; ++j)
		{
			const int face_id = mesh.element_faces[i].member_array[j];
			for (int node_id : mesh.face[face_id].member_array)
			{
				mesh.element_nodes[i].member_array.push_back(node_id);
			}
		}

		auto& nodes = mesh.element_nodes[i].member_array;						//取别名，后续实际还是操作：mesh.element_nodes[i].member_array
		std::sort(nodes.begin(), nodes.end());									//从小到大排序，会有相邻重复元素, 
		const auto unique_begin = std::unique(nodes.begin(), nodes.end());		// std::unique() 不会真正删除元素，只是把不重复的元素移动到前面，重复的放在最后
		nodes.erase(unique_begin,nodes.end());									//{ 0, 1, 2, 3, 4, 5, ? , ? }unique_begin 指向第一个无效位置，也就是 ? 开始的位置,将后面无效数据删除
		mesh.element_nodes[i].num_member = static_cast<int>(nodes.size());
	}

	mesh.upper_anb_coeff_index.assign(mesh.num_interior_faces, 0);
	mesh.lower_anb_coeff_index.assign(mesh.num_interior_faces, 0);

	for (int i = 0; i < mesh.num_elements; ++i)
	{
		int face_position = 0;
		for (int i_face = 0; i_face < mesh.element_faces[i].num_member; ++i_face)
		{
			const int face_id = mesh.element_faces[i].member_array[i_face];
			if (face_id >= mesh.num_interior_faces)								//跳过边界面（无neighbour）：边界面不会参与非对角矩阵系数，要么加入源项对应的系数b,要么加入所属单元的矩阵主对角系数
			{
				continue;
			}

			if (i == mesh.face_owner[face_id])									//就记录这个面在 owner 单元内部面列表中的位置,对应上三角系数
			{
				mesh.upper_anb_coeff_index[face_id] = face_position;
			}
			else if (i == mesh.face_neighbour[face_id])							//就记录这个面在 neighbour 单元内部面列表中的位置,对应下三角系数
			{
				mesh.lower_anb_coeff_index[face_id] = face_position;
			}

			face_position += 1;
		}
	}
}

void MeshGeometry::buildNodeConnectivity(Mesh& mesh) const
{
	const int num_nodes = static_cast<int>(mesh.node.size());
	const int num_elements = mesh.num_elements;
	const int num_faces = mesh.num_faces;

	mesh.node_elements.assign(num_nodes, Mesh::mesh_struct_{});
	mesh.node_faces.assign(num_nodes, Mesh::mesh_struct_{});

	for (int i = 0; i < num_elements; ++i)
	{
		for (int node_id : mesh.element_nodes[i].member_array)
		{
			mesh.node_elements[node_id].member_array.push_back(i);
			mesh.node_elements[node_id].num_member += 1;
		}
	}

	for (int i = 0; i < num_faces; ++i)
	{
		for (int node_id : mesh.face[i].member_array)
		{
			mesh.node_faces[node_id].member_array.push_back(i);
			mesh.node_faces[node_id].num_member += 1;
		}
	}
}

void MeshGeometry::computeFaceGeometry(Mesh& mesh) const
{
	mesh.face_centroids.assign(mesh.face.size(), Mesh::Vec_xyz{});
	mesh.face_Sf.assign(mesh.face.size(), Mesh::Vec_xyz{});
	mesh.magSf.assign(mesh.face.size(), 0.0);

	for (int i = 0; i < mesh.num_faces; ++i)
	{
		double area = 0.0;
		Mesh::Vec_xyz sf{};
		Mesh::Vec_xyz centroid{};
		Mesh::Vec_xyz rough_centroid{};

		for (int node_id : mesh.face[i].member_array)
		{
			rough_centroid.x += mesh.node[node_id].x;
			rough_centroid.y += mesh.node[node_id].y;
			rough_centroid.z += mesh.node[node_id].z;
		}

		const double inv_node_count = 1.0 / static_cast<double>(mesh.face[i].num_nodes);
		rough_centroid.x *= inv_node_count;
		rough_centroid.y *= inv_node_count;
		rough_centroid.z *= inv_node_count;

		for (int j = 0; j < mesh.face[i].num_nodes; ++j)
		{
			const int node_2_id = mesh.face[i].member_array[j];
			const int node_3_id = mesh.face[i].member_array[(j + 1) % mesh.face[i].num_nodes];

			const Mesh::Vec_xyz point_1 = rough_centroid;
			const Mesh::Vec_xyz point_2 = mesh.node[node_2_id];
			const Mesh::Vec_xyz point_3 = mesh.node[node_3_id];

			Mesh::Vec_xyz local_centroid;
			local_centroid.x = (point_1.x + point_2.x + point_3.x) / 3.0;
			local_centroid.y = (point_1.y + point_2.y + point_3.y) / 3.0;
			local_centroid.z = (point_1.z + point_2.z + point_3.z) / 3.0;

			Mesh::Vec_xyz point_1_2;
			point_1_2.x = point_2.x - point_1.x;
			point_1_2.y = point_2.y - point_1.y;
			point_1_2.z = point_2.z - point_1.z;

			Mesh::Vec_xyz point_1_3;
			point_1_3.x = point_3.x - point_1.x;
			point_1_3.y = point_3.y - point_1.y;
			point_1_3.z = point_3.z - point_1.z;

			Mesh::Vec_xyz local_sf = crossVector(point_1_2, point_1_3);
			const double local_area = normVector(local_sf) * 0.5;

			local_sf.x *= 0.5;
			local_sf.y *= 0.5;
			local_sf.z *= 0.5;

			sf.x += local_sf.x;
			sf.y += local_sf.y;
			sf.z += local_sf.z;

			centroid.x += local_area * local_centroid.x;
			centroid.y += local_area * local_centroid.y;
			centroid.z += local_area * local_centroid.z;
			area += local_area;
		}

		if (area > 1.0e-30)
		{
			centroid.x /= area;
			centroid.y /= area;
			centroid.z /= area;
		}

		mesh.face_centroids[i] = centroid;
		mesh.face_Sf[i] = sf;
		mesh.magSf[i] = area;
	}
}

void MeshGeometry::computeElementGeometry(Mesh& mesh) const
{
	mesh.element_volume.assign(mesh.num_elements, 0.0);
	mesh.element_centroids.assign(mesh.num_elements, Mesh::Vec_xyz{});

	for (int i = 0; i < mesh.num_elements; ++i)
	{
		Mesh::Vec_xyz rough_element_centroid{};
		const int num_faces = mesh.element_faces[i].num_member;

		for (int j = 0; j < num_faces; ++j)
		{
			const int face_id = mesh.element_faces[i].member_array[j];
			rough_element_centroid.x += mesh.face_centroids[face_id].x;
			rough_element_centroid.y += mesh.face_centroids[face_id].y;
			rough_element_centroid.z += mesh.face_centroids[face_id].z;
		}

		if (num_faces > 0)
		{
			rough_element_centroid.x /= num_faces;
			rough_element_centroid.y /= num_faces;
			rough_element_centroid.z /= num_faces;
		}

		for (int j = 0; j < num_faces; ++j)
		{
			const int face_id = mesh.element_faces[i].member_array[j];

			Mesh::Vec_xyz cf;
			cf.x = mesh.face_centroids[face_id].x - rough_element_centroid.x;
			cf.y = mesh.face_centroids[face_id].y - rough_element_centroid.y;
			cf.z = mesh.face_centroids[face_id].z - rough_element_centroid.z;

			const double sub_volume = mesh.magSf[face_id] * normVector(cf) / 3.0;
			mesh.element_volume[i] += sub_volume;

			Mesh::Vec_xyz local_centroid;
			local_centroid.x = 0.75 * mesh.face_centroids[face_id].x + 0.25 * rough_element_centroid.x;
			local_centroid.y = 0.75 * mesh.face_centroids[face_id].y + 0.25 * rough_element_centroid.y;
			local_centroid.z = 0.75 * mesh.face_centroids[face_id].z + 0.25 * rough_element_centroid.z;

			mesh.element_centroids[i].x += local_centroid.x * sub_volume;
			mesh.element_centroids[i].y += local_centroid.y * sub_volume;
			mesh.element_centroids[i].z += local_centroid.z * sub_volume;
		}

		if (mesh.element_volume[i] > 1.0e-30)
		{
			mesh.element_centroids[i].x /= mesh.element_volume[i];
			mesh.element_centroids[i].y /= mesh.element_volume[i];
			mesh.element_centroids[i].z /= mesh.element_volume[i];
		}
	}
}

void MeshGeometry::computeFaceInterpolationAndWallDistance(Mesh& mesh) const
{
	mesh.face_CF.assign(mesh.face.size(), Mesh::Vec_xyz{});
	mesh.face_Cf.assign(mesh.face.size(), Mesh::Vec_xyz{});
	mesh.face_Ff.assign(mesh.face.size(), Mesh::Vec_xyz{});
	mesh.face_weight.assign(mesh.face.size(), 0.0);
	mesh.wallDistance.assign(mesh.face.size(), 0.0);
	mesh.wallDistance_limited.assign(mesh.face.size(), 0.0);

	for (int i = 0; i < mesh.num_interior_faces; ++i)
	{
		const Mesh::Vec_xyz n = unitVector(mesh.face_Sf[i]);
		const int owner = mesh.face_owner[i];
		const int neighbour = mesh.face_neighbour[i];

		//两相邻单元体心距离
		mesh.face_CF[i].x = mesh.element_centroids[neighbour].x - mesh.element_centroids[owner].x;			//面法向朝外owner -> neighbour：所以是:neighbour - owner
		mesh.face_CF[i].y = mesh.element_centroids[neighbour].y - mesh.element_centroids[owner].y;
		mesh.face_CF[i].z = mesh.element_centroids[neighbour].z - mesh.element_centroids[owner].z;

		//面心到单元体心距离
		mesh.face_Cf[i].x = mesh.face_centroids[i].x - mesh.element_centroids[owner].x;
		mesh.face_Cf[i].y = mesh.face_centroids[i].y - mesh.element_centroids[owner].y;
		mesh.face_Cf[i].z = mesh.face_centroids[i].z - mesh.element_centroids[owner].z;

		//面心到相邻单元体心距离
		mesh.face_Ff[i].x = mesh.face_centroids[i].x - mesh.element_centroids[neighbour].x;
		mesh.face_Ff[i].y = mesh.face_centroids[i].y - mesh.element_centroids[neighbour].y;
		mesh.face_Ff[i].z = mesh.face_centroids[i].z - mesh.element_centroids[neighbour].z;

		const double owner_distance = dotVector(mesh.face_Cf[i], n);					// owner 体心到面心的法向距离，记为 dO
		const double neighbour_distance = dotVector(mesh.face_Ff[i], n);				// neighbour 体心到面心，为负，记为 -dN
		const double denominator = owner_distance - neighbour_distance;
		mesh.face_weight[i] = std::abs(denominator) > 1.0e-30 ? neighbour_distance / denominator : 0.5;	
		//面心到单元体心距离越近，权重越大，后续：phi_f = face_weight * phi_owner + (1.0 - face_weight) * phi_neighbour;
		//face_weight 明确为 owner权重，而不是neighbour 权重
	}

	for (int i = mesh.num_interior_faces; i < mesh.num_faces; ++i)
	{
		const Mesh::Vec_xyz n = unitVector(mesh.face_Sf[i]);
		const int owner = mesh.face_owner[i];

		mesh.face_CF[i].x = mesh.face_centroids[i].x - mesh.element_centroids[owner].x;
		mesh.face_CF[i].y = mesh.face_centroids[i].y - mesh.element_centroids[owner].y;
		mesh.face_CF[i].z = mesh.face_centroids[i].z - mesh.element_centroids[owner].z;

		mesh.face_Cf[i] = mesh.face_CF[i];
		mesh.face_weight[i] = 1.0;
		mesh.wallDistance[i] = std::max(dotVector(mesh.face_Cf[i], n), small);
		mesh.wallDistance_limited[i] = std::max(mesh.wallDistance[i], 0.05 * normVector(mesh.face_Cf[i]));
	}
}

void MeshGeometry::computeBoundaryPatchArea(Mesh& mesh) const
{
	mesh.boundary_patch_area.assign(mesh.num_boundary_patchs, 0.0);

	for (int i = 0; i < mesh.num_boundary_patchs; ++i)
	{
		auto& patch = mesh.Vec_Mesh_boundary_patchs[i];
		if (patch.type == "wall")
		{
			patch.area = 0.0;
			continue;
		}

		double sum_patch_area = 0.0;
		const int start_face = patch.start_bdy_patch_face_Index;
		const int num_faces = patch.num_bdy_patch_faces;
		for (int j = start_face; j < start_face + num_faces; ++j)
		{
			sum_patch_area += mesh.magSf[j];
		}

		patch.area = sum_patch_area;
		mesh.boundary_patch_area[i] = sum_patch_area;
	}
}

bool MeshGeometry::checkCavityIfNeedPref(Mesh& mesh) const
{
	mesh.closed = true;

	for (int i = 0; i < mesh.num_boundary_patchs; ++i)
	{
		const std::string& patch_type = mesh.Vec_Mesh_boundary_patchs[i].type;
		if (patch_type == "inlet" || patch_type == "outlet" || patch_type == "patch")
		{
			mesh.closed = false;
			return true;
		}
	}

	return false;
}