#pragma once
#include<iostream>
#include<string>
using namespace std;

class StaticClass
{
public:
	StaticClass();
	~StaticClass();

	//声明全局静态变量
	static std::string case_file_path;
	static bool flag;

private:

};