#pragma once
#include<vector>
#include<string>
#include<cmath>
#include"mesh.h"
#include"foam_mesh_reader.h"
#include"foam_field_reader.h"
using namespace std;

class FoamSystemReader
{
public:

	struct ControlDict
	{
		std::string application = "no_copy_string";
		std::string startFrom = "startTime";
		double startTime = 0.0;
		std::string stopAt = "endTime";
		double endTime = 100.0;
		double deltaT = 1.0;
		std::string writeControl = "timeStep";
		int writeInterval = 10;
	};

	struct Transport
	{
		std::string transportModel = "Newtonian";
		double rho = 1.0;
		double nu = 1.0e-5;
	};

	FoamSystemReader();
	explicit FoamSystemReader(std::string case_file_path);

	bool read();
	bool readControlDict();
	bool readTransportProperties();

	const ControlDict& controlDict() const;
	const Transport& transport() const;

private:
	std::string systemFile(const std::string& file_name) const;
	std::string constantFile(const std::string& file_name) const;

	std::string case_file_path_;
	ControlDict control_;
	Transport transport_;
};
class Read_P_U_Condition
{
public:
	//那就需要速度场、压力场

	struct boundaryfied
	{
		std::string mesh_name = "";
		std::string boundary_name = "";
		std::string boundary_type = "";
		double bounadry_value[3] = { 0,0,0 };
	};

	vector<boundaryfied> Boundary_u;//存放边界面的：名称、类型（fixedValue\zeroGradient;）、value值（对应fixedValue类型）
	vector<boundaryfied> Boundary_P;//存放边界面的：名称、类型（fixedValue\zeroGradient;）、value值


	void readU();
	void readP();

};

template<typename T>//可能是速度、压力、粘度
class boundaryfield
{	
	//typedef struct boundary
	//{
	//	string mesh_name = "";
	//	string boundary_name = "";
	//	string boundary_type = "";
	//	double bounadry_value = "0.0";
	//};

	//vector<boundary> U;
	//vector<boundary> P;
};


class Fluid: public Mesh
{
public:
	Fluid();
	~Fluid();

	// p stores the cell-centered pressure field; U stores the cell-centered velocity field.
	// Boundary conditions are kept inside the corresponding VolField objects.
	VolScalarField p;
	VolVectorField U;

	double rho = 1.0;
	double nu = 1.0e-5;
	double dt = 0.0;
};

inline Fluid::Fluid()
{
	p.name = "p";
	U.name = "U";
}

inline Fluid::~Fluid()
{

}
class Equation : public Fluid
{
	void set_p_equation();
	void set_u_equation();
};
