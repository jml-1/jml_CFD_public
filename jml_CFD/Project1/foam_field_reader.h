#pragma once

#include <string>

#include "field.h"
#include "mesh.h"

// FoamFieldReader 专门读取 OpenFOAM 时间目录下的场文件，例如 0/U 和 0/p。
// 当前阶段支持 uniform internalField，以及 fixedValue / zeroGradient 等常见边界条件。
class FoamFieldReader
{
public:
	FoamFieldReader();
	explicit FoamFieldReader(std::string case_file_path);

	// 读取 volScalarField，例如压力 p。
	bool readVolScalarField(const std::string& field_name, const Mesh& mesh, VolScalarField& field) const;

	// 读取 volVectorField，例如速度 U。
	bool readVolVectorField(const std::string& field_name, const Mesh& mesh, VolVectorField& field) const;

private:
	// 拼接时间目录下的场文件路径：case/time/fieldName。
	std::string timeFieldFile(const std::string& time_name, const std::string& field_name) const;

	std::string case_file_path_;
	std::string start_time_name_ = "0"; // 当前先读取 0 时刻初始场，后续可由 controlDict.startTime 决定。
};