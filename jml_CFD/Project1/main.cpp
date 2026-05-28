#include <iostream>
#include <fstream>
#include"cfd_solver.h"
#include"static.h"
using namespace std;

int main()
{

	//第零步：文件路径读取
	//分析：文件路径是一串字符，数据类型：string, 定义为全局静态变量(即为该变量独一份，全局都能随时用)
	StaticClass::case_file_path = "D:\\mycode\\MyCFD\\jml_CFD\\test_case\\test_case_4_4";
	string log_path = StaticClass::case_file_path + "\\log.txt";
	std::ofstream logFile(log_path);

	std::streambuf* originalBuf = std::cout.rdbuf();
	if (logFile.is_open())
	{
		std::cout.rdbuf(logFile.rdbuf());//重定向：将输出信息从控制台输出到log文件中
	}
	
	//第一步：网格文件读取
	Mesh mesh;
	FoamMeshReader meshReader(StaticClass::case_file_path);
	FoamSystemReader systemReader(StaticClass::case_file_path);
	FoamFieldReader fieldReader(StaticClass::case_file_path);
	MeshGeometry meshGeometry;
	
	
	//读取网格polyMesh
	if (!meshReader.read(mesh))
	{
		std::cout.rdbuf(originalBuf);
		std::cerr << "Failed to read OpenFOAM polyMesh files." << std::endl;
		return 1;
	}

	//网格信息后处理
	meshGeometry.build(mesh);

	//第二步：控制参数读取system
	if (!systemReader.read())
	{
		std::cout.rdbuf(originalBuf);
		std::cerr << "Failed to read system dictionaries." << std::endl;
		return 1;
	}
	
	//第三步：建立流场
	Fluid fluid;
	fluid.rho = systemReader.transport().rho;
	fluid.nu = systemReader.transport().nu;
	fluid.dt = systemReader.controlDict().deltaT;

	// Read initial velocity field U and pressure field p into Fluid.
	if (!fieldReader.readVolVectorField("U", mesh, fluid.U) ||
		!fieldReader.readVolScalarField("p", mesh, fluid.p))
	{
		std::cout.rdbuf(originalBuf);
		std::cerr << "Failed to read initial fields U/p." << std::endl;
		return 1;
	}

	//建立方程
	//我们从最简单的三维对流方程出发，这样就只需要读取速度场文件即可进行建立方程



	std::cout.rdbuf(originalBuf);
	return 0;
}