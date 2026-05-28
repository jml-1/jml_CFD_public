#include "../foam_mesh_reader.h"
#include "../foam_field_reader.h"
#include "../static.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

namespace
{
bool nearlyEqual(double a, double b, double eps = 1.0e-12)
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

void expectVector(const MeshVector3& value, double x, double y, double z, const char* message)
{
	expectTrue(nearlyEqual(value.x, x), message);
	expectTrue(nearlyEqual(value.y, y), message);
	expectTrue(nearlyEqual(value.z, z), message);
}
}

int main()
{
	const std::string casePath = "D:\\mycode\\MyCFD\\jml_CFD\\test_case\\test_case_4_4";
	StaticClass::case_file_path = casePath;

	Mesh mesh;
	FoamMeshReader meshReader(casePath);
	expectTrue(meshReader.read(mesh), "read polyMesh");

	FoamFieldReader fieldReader(casePath);
	VolVectorField U;
	VolScalarField p;

	expectTrue(fieldReader.readVolVectorField("U", mesh, U), "read U");
	expectTrue(fieldReader.readVolScalarField("p", mesh, p), "read p");

	expectTrue(U.name == "U", "U field name");
	expectTrue(p.name == "p", "p field name");
	expectTrue(U.internalField.size() == static_cast<std::size_t>(mesh.num_elements), "U internal size");
	expectTrue(p.internalField.size() == static_cast<std::size_t>(mesh.num_elements), "p internal size");
	expectVector(U.uniformInternalValue, 1.0, 0.0, 0.0, "U uniform value");
	expectTrue(nearlyEqual(p.uniformInternalValue, 0.0), "p uniform value");

	expectTrue(U.boundaryField.size() == static_cast<std::size_t>(mesh.num_boundary_patchs), "U boundary size");
	expectTrue(p.boundaryField.size() == static_cast<std::size_t>(mesh.num_boundary_patchs), "p boundary size");

	for (int i = 0; i < mesh.num_boundary_patchs; ++i)
	{
		expectTrue(U.boundaryField[i].patchName == mesh.Vec_Mesh_boundary_patchs[i].name, "U patch name");
		expectTrue(p.boundaryField[i].patchName == mesh.Vec_Mesh_boundary_patchs[i].name, "p patch name");
	}

	expectTrue(U.boundaryField[1].patchName == "inlet", "U inlet patch");
	expectTrue(U.boundaryField[1].type == "fixedValue", "U inlet type");
	expectTrue(U.boundaryField[1].hasValue, "U inlet has value");
	expectVector(U.boundaryField[1].value, 1.0, 0.0, 0.0, "U inlet value");

	expectTrue(p.boundaryField[3].patchName == "outlet", "p outlet patch");
	expectTrue(p.boundaryField[3].type == "fixedValue", "p outlet type");
	expectTrue(p.boundaryField[3].hasValue, "p outlet has value");
	expectTrue(nearlyEqual(p.boundaryField[3].value, 0.0), "p outlet value");

	std::cout << "FoamFieldReader U/p tests passed" << std::endl;
	return 0;
}