#include"GPU_Mesh.cuh"

void GPU_Mesh::CopyData_point(Mesh& mesh, std::shared_ptr<GPU_Mesh>& GPU_Mesh)
{
	GPU_Mesh->num_point = static_cast<int>(mesh.nodeCount());
}