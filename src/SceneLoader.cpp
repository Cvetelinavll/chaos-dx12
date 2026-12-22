#include "SceneLoader.h"

#include <fstream>
#include <sstream>
#include <cassert>
#include <rapidjson/document.h>

std::vector<RTVertex> loadCrtsceneVertices(const std::wstring& filePath)
{
	std::vector<RTVertex> vertices;

	std::ifstream file(filePath);
	if (!file.is_open())
	{
		return vertices;
	}

	std::stringstream buffer;
	buffer << file.rdbuf();
	const std::string json = buffer.str();

	rapidjson::Document doc;
	doc.Parse(json.c_str());
	assert(!doc.HasParseError());
	assert(doc.HasMember("objects") && doc["objects"].IsArray());

	for (const auto& object : doc["objects"].GetArray())
	{
		const auto& sceneVertices = object["vertices"].GetArray();
		const auto& sceneTriangles = object["triangles"].GetArray();

		for (rapidjson::SizeType i = 0; i < sceneTriangles.Size(); ++i)
		{
			const rapidjson::SizeType vertexIdx = sceneTriangles[i].GetUint();

			RTVertex vertex;
			vertex.x = sceneVertices[3 * vertexIdx + 0].GetFloat();
			vertex.y = sceneVertices[3 * vertexIdx + 1].GetFloat();
			vertex.z = sceneVertices[3 * vertexIdx + 2].GetFloat();
			vertices.push_back(vertex);
		}
	}

	return vertices;
}