#include<iostream>
#include<fstream>
#include<string>
#include <sstream> // 必须包含此头文件
#include"cfd_solver.h"
#include"static.h"
#include<algorithm>
#include <regex>
#include<utility>

//using namespace std;
std::size_t PolyMesh::nodeCount() const
{
	return node.size();
}

std::size_t PolyMesh::faceCount() const
{
	return face.size();
}

/*------------------------------------------- */

namespace
{
std::string trim(const std::string& text)
{
	const auto begin = text.find_first_not_of(" \t\r\n");
	if (begin == std::string::npos)
	{
		return "";
	}

	const auto end = text.find_last_not_of(" \t\r\n");
	return text.substr(begin, end - begin + 1);
}

std::string stripLineComment(const std::string& line)
{
	const auto comment_pos = line.find("//");
	if (comment_pos == std::string::npos)
	{
		return line;
	}

	return line.substr(0, comment_pos);
}

std::string stripTrailingSemicolon(std::string value)
{
	value = trim(value);
	while (!value.empty() && value.back() == ';')
	{
		value.pop_back();
		value = trim(value);
	}
	return value;
}

bool parseKeyValueLine(const std::string& raw_line, std::string& key, std::string& value)
{
	std::string line = trim(stripLineComment(raw_line));
	if (line.empty() || line == "{" || line == "}" || line == "(" || line == ")")
	{
		return false;
	}

	if (line.find("/*") != std::string::npos || line.find('*') != std::string::npos)
	{
		return false;
	}

	std::istringstream stream(line);
	if (!(stream >> key))
	{
		return false;
	}

	std::getline(stream, value);
	value = stripTrailingSemicolon(value);
	return !key.empty() && !value.empty();
}

double parseLastScalar(const std::string& value, double fallback)
{
	static const std::regex scalar_regex(R"([-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?)");
	double result = fallback;
	bool found = false;

	for (std::sregex_iterator it(value.begin(), value.end(), scalar_regex), end; it != end; ++it)
	{
		result = std::stod(it->str());
		found = true;
	}

	return found ? result : fallback;
}

int parseLastInteger(const std::string& value, int fallback)
{
	return static_cast<int>(parseLastScalar(value, static_cast<double>(fallback)));
}
}

FoamSystemReader::FoamSystemReader()
	: case_file_path_(StaticClass::case_file_path)
{
}

FoamSystemReader::FoamSystemReader(std::string case_file_path)
	: case_file_path_(std::move(case_file_path))
{
}

std::string FoamSystemReader::systemFile(const std::string& file_name) const
{
	return case_file_path_ + "\\system\\" + file_name;
}

std::string FoamSystemReader::constantFile(const std::string& file_name) const
{
	return case_file_path_ + "\\constant\\" + file_name;
}

bool FoamSystemReader::read()
{
	return readControlDict() && readTransportProperties();
}

const FoamSystemReader::ControlDict& FoamSystemReader::controlDict() const
{
	return control_;
}

const FoamSystemReader::Transport& FoamSystemReader::transport() const
{
	return transport_;
}

bool FoamSystemReader::readControlDict()
{
	std::ifstream controlDict_file(systemFile("controlDict"));
	if (!controlDict_file.is_open())
	{
		std::cout << "Cannot open 'system\\controlDict' file, please check the path" << std::endl;
		return false;
	}

	std::string line;
	while (std::getline(controlDict_file, line))
	{
		std::string key;
		std::string value;
		if (!parseKeyValueLine(line, key, value))
		{
			continue;
		}

		if (key == "application")
		{
			control_.application = value;
		}
		else if (key == "startFrom")
		{
			control_.startFrom = value;
		}
		else if (key == "startTime")
		{
			control_.startTime = parseLastScalar(value, control_.startTime);
		}
		else if (key == "stopAt")
		{
			control_.stopAt = value;
		}
		else if (key == "endTime")
		{
			control_.endTime = parseLastScalar(value, control_.endTime);
		}
		else if (key == "deltaT")
		{
			control_.deltaT = parseLastScalar(value, control_.deltaT);
		}
		else if (key == "writeControl")
		{
			control_.writeControl = value;
		}
		else if (key == "writeInterval")
		{
			control_.writeInterval = parseLastInteger(value, control_.writeInterval);
		}
	}

	std::cout << "controlDict: application = " << control_.application
		<< ", startTime = " << control_.startTime
		<< ", endTime = " << control_.endTime
		<< ", deltaT = " << control_.deltaT
		<< ", writeInterval = " << control_.writeInterval << std::endl;
	return true;
}

bool FoamSystemReader::readTransportProperties()
{
	std::string file_path = constantFile("transportProperties");
	std::ifstream transport_file(file_path);

	if (!transport_file.is_open())
	{
		file_path = constantFile("physicalProperties");
		transport_file.open(file_path);
	}

	if (!transport_file.is_open())
	{
		std::cout << "Cannot open transport properties file, use default rho = "
			<< transport_.rho << ", nu = " << transport_.nu << std::endl;
		return true;
	}

	std::string line;
	while (std::getline(transport_file, line))
	{
		std::string key;
		std::string value;
		if (!parseKeyValueLine(line, key, value))
		{
			continue;
		}

		if (key == "transportModel")
		{
			transport_.transportModel = value;
		}
		else if (key == "rho")
		{
			transport_.rho = parseLastScalar(value, transport_.rho);
		}
		else if (key == "nu")
		{
			transport_.nu = parseLastScalar(value, transport_.nu);
		}
	}

	std::cout << "transport: model = " << transport_.transportModel
		<< ", rho = " << transport_.rho
		<< ", nu = " << transport_.nu << std::endl;
	return true;
}
void Read_P_U_Condition::readU()
{
	string Condition_U_file_path = StaticClass::case_file_path;
	Condition_U_file_path += "\\0\\U";

	ifstream Condition_U_file; //定义一个文件输入流

	// 打开文件，检查是否成功
	Condition_U_file.open(Condition_U_file_path);
	if (!Condition_U_file.is_open()) {
		std::cerr << "Error: Could not open file " << Condition_U_file_path << std::endl;
		return; // 打开文件失败，退出
	}

	string line;
	bool inBoundaryField = false;
	boundaryfied currentBoundary;
	bool boundaryNameFound = false;
	int braceCount = 0; // 用于匹配 '{' 和 '}'
	// 只使用一次正则表达式，不重复编译
	std::regex boundaryRegex(R"(\s*([a-zA-Z0-9_]+)\s*)"); // 匹配 boundary_name（不要求 { 在同一行）

	while (std::getline(Condition_U_file, line)) {
		// 跳过注释行
		if (line.find("/*") != string::npos || line.find("//") != string::npos) {
			continue; // 继续到下一行
		}
		
		// 进入 boundaryField 部分
		if (line.find("boundaryField") != string::npos) {
			inBoundaryField = true;
			continue;
		}
		else
		{
			if (!inBoundaryField)
			{
				continue;
			}
			
		}

		if (inBoundaryField) {
			std::smatch match;

			// 尝试匹配 boundary_name
			if (!boundaryNameFound && std::regex_match(line, match, boundaryRegex)) {
				currentBoundary.boundary_name = match[1];  // 提取边界名称
				boundaryNameFound = true;  // 标记名称已找到
			}

			// 匹配到 `{` 时，增加 braceCount
			if (line.find("{") != string::npos) {
				braceCount++;
			}

			// 读取类型
			if (line.find("type") != string::npos) {
				size_t pos = line.find("type") + 5; // 'type' 后面是空格
				currentBoundary.boundary_type = line.substr(pos, line.find(';', pos) - pos);
			}

			// 读取边界值（速度或压力）
			if (line.find("value") != string::npos) {
				// 查找括号的位置
				size_t openParenPos = line.find('(');
				size_t closeParenPos = line.find(')', openParenPos);
				if (openParenPos != std::string::npos && closeParenPos != std::string::npos) {
					// 提取括号中的部分字符串
					std::string values = line.substr(openParenPos + 1, closeParenPos - openParenPos - 1);

					// 创建字符串流来解析数值
					std::istringstream valueStream(values);

					// 从字符串流中读取数值
					valueStream >> currentBoundary.bounadry_value[0]
								>> currentBoundary.bounadry_value[1]
								>> currentBoundary.bounadry_value[2];

					// 可选：调试输出，检查读取的值
					std::cout << "Boundary values: "
						<< currentBoundary.bounadry_value[0] << " "
						<< currentBoundary.bounadry_value[1] << " "
						<< currentBoundary.bounadry_value[2] << std::endl;
				}
			}
		}

		// 退出 boundaryField 部分
		if (line.find("}") != string::npos) {
			braceCount--;
			
			if (braceCount != 0) {
				Boundary_u.push_back(currentBoundary); // 保存当前边界
				boundaryNameFound = false; // 重置标志，准备处理下一个边界
				currentBoundary = boundaryfied(); // 清空当前边界数据
			}
			else
			{
				inBoundaryField = false; // 结束 boundaryField 部分 
			}
		}
	}

	Condition_U_file.close(); // 关闭文件
}

void Read_P_U_Condition::readP()
{

}



void Equation::set_p_equation()
{
	//建立连续性残差方程：
	//连续性方程的个数：压力存储在每个网格格心，一个网格就是一个压力方程


}

void Equation::set_u_equation()
{

}

