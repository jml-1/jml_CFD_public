#pragma once

#include <string>
#include <vector>
#include <cstddef>

// 网格模块的基础三维向量类型。
// 当前既用于节点坐标，也用于面心、体心、法向量等几何量。
struct MeshVector3
{
	double x = 0.0;
	double y = 0.0;
	double z = 0.0;
};

// 一个面的节点组成。
// 每个面包含的节点数不固定，三角形面为 3，四边形面为 4，非结构网格中也可能更多；
// 因此节点编号列表使用 vector，便于按 OpenFOAM faces 文件动态读取。
struct MeshFaceNode
{
	int num_nodes = 0;
	std::vector<int> member_array;
};

// OpenFOAM polyMesh/boundary 中的一个 patch 描述。
// patch 数量、名称和类型都由算例决定，适合使用 vector 在读取时动态扩展。
struct MeshBoundaryPatch
{
	std::string name;
	std::string type;
	int num_bdy_patch_faces = 0;
	int start_bdy_patch_face_Index = 0;
	double area = 0.0;
};

// 通用的“某个对象关联的一组编号”结构。
// 例如一个单元关联多个面、多个节点、多个相邻单元；数量随网格拓扑变化，所以内部用 vector。
struct MeshAddressing
{
	int num_member = 0;
	std::vector<int> member_array;
};

// 原始网格拓扑数据，对应 OpenFOAM polyMesh 的 points/faces/owner/neighbour。
// 这些数据在读取阶段大小不完全固定，且需要频繁 push_back/resize，因此直接用 vector 管理内存。
class PolyMesh
{
public:
	using node_xyz = MeshVector3;
	using face_node = MeshFaceNode;

	std::vector<node_xyz> node;
	std::vector<face_node> face;

	std::vector<int> face_owner;
	std::vector<int> face_neighbour;

	int num_elements = 0;
	int num_faces = 0;
	int num_interior_faces = 0;
	int num_boundary_faces = 0;
	int num_boundary_elements = 0;

	bool closed = true;

	// 对外提供数量查询接口，避免其他模块直接依赖内部容器名称。
	std::size_t nodeCount() const;
	std::size_t faceCount() const;
};

// 边界 patch 数据独立出来，便于后续扩展边界条件模块。
//边界patch类集合
class MeshBoundary
{
public:
	using boundary_patch_struct = MeshBoundaryPatch;
	std::vector<boundary_patch_struct> Vec_Mesh_boundary_patchs;
	int num_boundary_patchs = 0;
};

//主要保存反向索引：// 点、面、单元的链接关系。不使用指针数组，使用std::vector<mesh_struct_>，这样可以减少手动 delete[] 和拷贝风险。
class MeshConnectivity
{
public:
	using mesh_struct_ = MeshAddressing;


	std::vector<mesh_struct_> node_faces;
	std::vector<mesh_struct_> node_elements;

	//face_nodes      已经在 PolyMesh::face 里
	//face_elements   已经在 PolyMesh::face_owner / face_neighbour 里

	std::vector<mesh_struct_> element_nodes;
	std::vector<mesh_struct_> element_faces;
	std::vector<mesh_struct_> element_neighbours;

	std::vector<int> upper_anb_coeff_index;
	std::vector<int> lower_anb_coeff_index;
};

// 网格几何缓存，包括面心、面法向面积矢量、单元体积、体心、插值权重和壁面距离等。
// 这些量不是 OpenFOAM 文件直接给出的，而是在读取拓扑后计算得到，供离散算子高频访问。
class Mesh;

class MeshGeometry
{
public:
	using Vec_xyz = MeshVector3;

	std::vector<Vec_xyz> face_centroids;		//面心：用途：边界条件、插值权重
	std::vector<Vec_xyz> face_Sf;				//面法向矢量面积：用途：通量、扩散项、压力梯度
	std::vector<double> magSf;					//面面积(|Sf|=face_area)：用途：法向梯度、边界通量

	std::vector<Vec_xyz> element_centroids;		//梯度、面插值、距离计算
	std::vector<double> element_volume;			//瞬态项、压力项、源项、残差归一化

	// 面到单元中心的向量、owner-neighbour 距离向量和插值权重。
	// 这些量在有限体积离散中会被大量访问，连续数组形式便于后续迁移到 vector 或 GPU buffer。
	std::vector<Vec_xyz> face_CF;		//相邻单元体心的距离
	std::vector<Vec_xyz> face_Cf;		//面到单元中心的距离
	std::vector<Vec_xyz> face_Ff;		//面到相邻单元中心的距离   f:代表面
	std::vector<double> face_weight;	//两相邻单元间的中心距离

	// 边界面壁面距离缓存，主要服务于壁面函数、湍流模型或近壁处理。
	std::vector<double> wallDistance;	//几何上真实计算的壁面距离
	std::vector<double> wallDistance_limited;	//数值上限制的壁面距离：目的：1 / wall_dist、nu / wall_dist 等壁面数值计算防止出现距离过小导致数值问题

	std::vector<double> boundary_patch_area;

	void build(Mesh& mesh) const;
	void buildElementConnectivity(Mesh& mesh) const;
	void buildNodeConnectivity(Mesh& mesh) const;
	void computeFaceGeometry(Mesh& mesh) const;
	void computeElementGeometry(Mesh& mesh) const;
	void computeFaceInterpolationAndWallDistance(Mesh& mesh) const;
	void computeBoundaryPatchArea(Mesh& mesh) const;
	bool checkCavityIfNeedPref(Mesh& mesh) const;

};

// 当前项目对外使用的兼容入口。
// Mesh 继承四个拆分后的模块，使旧代码仍可使用 mesh.face_owner、mesh.face_centroids、
// Mesh::Vec_xyz 等接口；后续可以逐步把算法函数改成接收更具体的 PolyMesh/MeshGeometry。


class Mesh : public PolyMesh, public MeshBoundary, public MeshConnectivity, public MeshGeometry
{public:

	//将继承类中的别名结构体重新暴露一遍：方便Mesh类直接调用，没有额外内存，用于兼容接口
	using node_xyz = PolyMesh::node_xyz;
	using face_node = PolyMesh::face_node;
	using boundary_patch_struct = MeshBoundary::boundary_patch_struct;
	using mesh_struct_ = MeshConnectivity::mesh_struct_;
	using Vec_xyz = MeshGeometry::Vec_xyz;

	Mesh() = default;
	Mesh(const Mesh&) = delete;
	Mesh& operator=(const Mesh&) = delete;
	~Mesh() = default;
};