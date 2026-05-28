#include "cuda_runtime.h"
#include "device_launch_parameters.h"
#include <stdio.h>
/*以上头文件是CUDA基本头文件*/

#include"cfd_solver.h"
#include<memory> // for std::shared_ptr
using namespace std;
class GPU_Mesh
{
public:

	
	//定义GPU基础数据类型
	int num_element;
	int num_face;
	int num_point;

	int* element;
	int* face;
	int* point;

	//
	double3* point_coordinate;

	GPU_Mesh();
	~GPU_Mesh();

	void CopyData_From_CPU_to_GPU(Mesh& mesh, std::shared_ptr<GPU_Mesh>& GPU_Mesh);

private:
	void CopyData_point(Mesh& mesh, std::shared_ptr<GPU_Mesh>& GPU_Mesh);
	void CopyData_face(Mesh& mesh, std::shared_ptr<GPU_Mesh>& GPU_Mesh);
	void CopyData_owner(Mesh& mesh, std::shared_ptr<GPU_Mesh>& GPU_Mesh);
	void CopyData_neighbour(Mesh& mesh, std::shared_ptr<GPU_Mesh>& GPU_Mesh);
};

GPU_Mesh::GPU_Mesh()
	: num_element(0),
	num_face(0),
	num_point(0),
	element(nullptr),
	face(nullptr),
	point(nullptr),
	point_coordinate(nullptr)
{
}

GPU_Mesh::~GPU_Mesh()
{
}