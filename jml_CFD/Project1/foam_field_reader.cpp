#include "foam_field_reader.h"
#include "static.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <regex>
#include <sstream>
#include <string>
#include <utility>

namespace
{
// 去掉字符串两端空白，便于解析 OpenFOAM 字典行。
std::string trimText(const std::string& text)
{
	const auto begin = text.find_first_not_of(" \t\r\n");
	if (begin == std::string::npos)
	{
		return "";
	}

	const auto end = text.find_last_not_of(" \t\r\n");
	return text.substr(begin, end - begin + 1);
}

// 去掉单行注释。OpenFOAM 文件中 // 后面的内容不参与解析。
std::string stripLineCommentText(const std::string& line)
{
	const auto comment_pos = line.find("//");
	if (comment_pos == std::string::npos)
	{
		return line;
	}

	return line.substr(0, comment_pos);
}

// 去掉 OpenFOAM 字典条目末尾的分号，例如 uniform 0; -> uniform 0。
std::string stripTrailingSemicolonText(std::string value)
{
	value = trimText(value);
	while (!value.empty() && value.back() == ';')
	{
		value.pop_back();
		value = trimText(value);
	}
	return value;
}

// 清洗一行文本：去空白、去注释、跳过 FoamFile 头部装饰行。
std::string cleanFoamLine(const std::string& raw_line)
{
	std::string line = trimText(stripLineCommentText(raw_line));
	if (line.empty())
	{
		return "";
	}

	if (line.find("/*") != std::string::npos || line.find("*/") != std::string::npos)
	{
		return "";
	}

	if (line.find('*') != std::string::npos)
	{
		return "";
	}

	return line;
}

// 解析普通 key-value 行，例如 type fixedValue; 或 internalField uniform 0;。
bool parseKeyValueLineText(const std::string& line, std::string& key, std::string& value)
{
	std::string clean_line = cleanFoamLine(line);
	if (clean_line.empty() || clean_line == "{" || clean_line == "}" || clean_line == "(" || clean_line == ")")
	{
		return false;
	}

	std::istringstream stream(clean_line);
	if (!(stream >> key))
	{
		return false;
	}

	std::getline(stream, value);
	value = stripTrailingSemicolonText(value);
	return !key.empty() && !value.empty();
}

// 从文本中提取所有数字，供标量值和矢量值解析共用。
std::vector<double> parseScalars(const std::string& text)
{
	static const std::regex scalar_regex(R"([-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?)");
	std::vector<double> values;

	for (std::sregex_iterator it(text.begin(), text.end(), scalar_regex), end; it != end; ++it)
	{
		values.push_back(std::stod(it->str()));
	}

	return values;
}

// 解析 uniform 标量值，例如 uniform 0。
bool parseUniformScalar(const std::string& value_text, double& value)
{
	if (value_text.find("uniform") == std::string::npos)
	{
		return false;
	}

	const auto values = parseScalars(value_text);
	if (values.empty())
	{
		return false;
	}

	value = values.back();
	return true;
}

// 解析 uniform 矢量值，例如 uniform (1 0 0)。
bool parseUniformVector(const std::string& value_text, MeshVector3& value)
{
	if (value_text.find("uniform") == std::string::npos)
	{
		return false;
	}

	const auto values = parseScalars(value_text);
	if (values.size() < 3)
	{
		return false;
	}

	value.x = values[values.size() - 3];
	value.y = values[values.size() - 2];
	value.z = values[values.size() - 1];
	return true;
}

std::string fieldValueToString(double value)
{
	std::ostringstream stream;
	stream << value;
	return stream.str();
}

std::string fieldValueToString(const MeshVector3& value)
{
	std::ostringstream stream;
	stream << "(" << value.x << " " << value.y << " " << value.z << ")";
	return stream.str();
}

// 读取 boundaryField 中的 patch 名称，兼容 patch 名称和左花括号写在同一行的格式。
std::string parsePatchName(std::string line)
{
	line = cleanFoamLine(line);
	const auto brace_pos = line.find('{');
	if (brace_pos != std::string::npos)
	{
		line = line.substr(0, brace_pos);
	}

	return trimText(line);
}

template<typename T>
bool parseUniformValue(const std::string& value_text, T& value);

template<>
bool parseUniformValue<double>(const std::string& value_text, double& value)
{
	return parseUniformScalar(value_text, value);
}

template<>
bool parseUniformValue<MeshVector3>(const std::string& value_text, MeshVector3& value)
{
	return parseUniformVector(value_text, value);
}

template<typename T>
bool validateBoundaryFieldWithMesh(const Mesh& mesh, const VolField<T>& field)
{
	if (field.boundaryField.size() != static_cast<std::size_t>(mesh.num_boundary_patchs))
	{
		std::cout << "Field '" << field.name << "' boundary patch count mismatch: field = "
			<< field.boundaryField.size() << ", mesh = " << mesh.num_boundary_patchs << std::endl;
		return false;
	}

	for (int i = 0; i < mesh.num_boundary_patchs; ++i)
	{
		const auto& field_patch = field.boundaryField[i];
		const auto& mesh_patch = mesh.Vec_Mesh_boundary_patchs[i];
		if (field_patch.patchName != mesh_patch.name)
		{
			std::cout << "Field '" << field.name << "' boundary patch name mismatch at patch "
				<< i << ": field = " << field_patch.patchName
				<< ", mesh = " << mesh_patch.name << std::endl;
			return false;
		}
	}

	return true;
}

template<typename T>
bool readVolFieldFile(const std::string& file_path, const std::string& field_name, const Mesh& mesh, VolField<T>& field)
{
	std::ifstream field_file(file_path);
	if (!field_file.is_open())
	{
		std::cout << "Cannot open field file: " << file_path << std::endl;
		return false;
	}

	field = VolField<T>{};
	field.name = field_name;

	// boundaryField 是一层字典，patch 又是内部子字典；下面几个状态变量用于跟踪当前解析层级。
	bool in_boundary_field = false;
	bool boundary_block_open = false;
	bool waiting_patch_brace = false;
	bool reading_patch = false;
	BoundaryField<T> current_patch;

	std::string line;
	while (std::getline(field_file, line))
	{
		const std::string clean_line = cleanFoamLine(line);
		if (clean_line.empty())
		{
			continue;
		}

		// 进入 boundaryField 之前，读取文件头、dimensions 和 internalField。
		if (!in_boundary_field)
		{
			std::string key;
			std::string value;
			if (parseKeyValueLineText(clean_line, key, value))
			{
				if (key == "class")
				{
					field.fieldClass = value;
				}
				else if (key == "dimensions")
				{
					field.dimensions = value;
				}
				else if (key == "internalField")
				{
					T internal_value{};
					if (!parseUniformValue<T>(value, internal_value))
					{
						std::cout << "Only uniform internalField is supported now: " << field_name << std::endl;
						return false;
					}

					field.internalFieldIsUniform = true;
					field.uniformInternalValue = internal_value;
					field.internalField.assign(mesh.num_elements, internal_value);//根据网格数进行场定义
				}
			}

			if (clean_line.find("boundaryField") == 0)
			{
				in_boundary_field = true;
				boundary_block_open = clean_line.find('{') != std::string::npos;
			}

			continue;
		}

		// boundaryField 的左花括号可能单独占一行。
		if (!boundary_block_open)
		{
			if (clean_line == "{")
			{
				boundary_block_open = true;
			}
			continue;
		}

		// patch 名称和左花括号可能分两行写，例如 inlet 换行后再写 {。
		if (waiting_patch_brace)
		{
			if (clean_line == "{")
			{
				waiting_patch_brace = false;
				reading_patch = true;
			}
			continue;
		}

		// 尚未进入某个 patch 子字典时，当前有效行应当是 patch 名称或 boundaryField 结束符。
		if (!reading_patch)
		{
			if (clean_line == "}")
			{
				break;
			}

			if (clean_line == "{")
			{
				continue;
			}

			const std::string patch_name = parsePatchName(clean_line);
			if (patch_name.empty())
			{
				continue;
			}

			current_patch = BoundaryField<T>{};
			current_patch.patchName = patch_name;

			if (clean_line.find('{') != std::string::npos)
			{
				reading_patch = true;
			}
			else
			{
				waiting_patch_brace = true;
			}
			continue;
		}

		// 当前 patch 子字典结束，保存该 patch 的边界条件。
		if (clean_line == "}")
		{
			field.boundaryField.push_back(current_patch);
			current_patch = BoundaryField<T>{};
			reading_patch = false;
			continue;
		}

		std::string key;
		std::string value;
		if (!parseKeyValueLineText(clean_line, key, value))
		{
			continue;
		}

		if (key == "type")
		{
			current_patch.type = value;
		}
		else if (key == "value")
		{
			if (value.find("uniform") == std::string::npos)
			{
				std::cout << "Only uniform boundary value is supported now: "
					<< field_name << "." << current_patch.patchName << std::endl;
				return false;
			}

			T boundary_value{};
			if (!parseUniformValue<T>(value, boundary_value))
			{
				std::cout << "Failed to parse boundary value: "
					<< field_name << "." << current_patch.patchName << std::endl;
				return false;
			}

			current_patch.hasValue = true;
			current_patch.isUniform = true;
			current_patch.valueType = "uniform";
			current_patch.value = boundary_value;
		}
	}

	if (field.internalField.size() != static_cast<std::size_t>(mesh.num_elements))
	{
		std::cout << "Field '" << field.name << "' internalField size mismatch: field = "
			<< field.internalField.size() << ", mesh cells = " << mesh.num_elements << std::endl;
		return false;
	}

	if (!validateBoundaryFieldWithMesh(mesh, field))
	{
		return false;
	}

	std::cout << "field " << field.name << ": internal size = " << field.internalField.size()
		<< ", boundary patches = " << field.boundaryField.size()
		<< ", internal uniform value = " << fieldValueToString(field.uniformInternalValue)
		<< std::endl;

	return true;
}
}

FoamFieldReader::FoamFieldReader()
	: case_file_path_(StaticClass::case_file_path)
{
}

FoamFieldReader::FoamFieldReader(std::string case_file_path)
	: case_file_path_(std::move(case_file_path))
{
}

std::string FoamFieldReader::timeFieldFile(const std::string& time_name, const std::string& field_name) const
{
	return case_file_path_ + "\\" + time_name + "\\" + field_name;
}

bool FoamFieldReader::readVolScalarField(const std::string& field_name, const Mesh& mesh, VolScalarField& field) const
{
	return readVolFieldFile(timeFieldFile(start_time_name_, field_name), field_name, mesh, field);
}

bool FoamFieldReader::readVolVectorField(const std::string& field_name, const Mesh& mesh, VolVectorField& field) const
{
	return readVolFieldFile(timeFieldFile(start_time_name_, field_name), field_name, mesh, field);
}