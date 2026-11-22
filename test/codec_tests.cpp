#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "corto/decoder.h"
#include "corto/encoder.h"

namespace {

typedef std::array<float, 3> Point;
typedef std::array<Point, 3> Triangle;

void require(bool condition, const std::string &message) {
	if(!condition)
		throw std::runtime_error(message);
}

std::vector<uint32_t> readFile(const std::string &path, int &fileSize) {
	std::ifstream file(path.c_str(), std::ios::binary);
	require(file.good(), "Cannot open file: " + path);

	file.seekg(0, std::ios::end);
	std::streamoff size = file.tellg();
	require(size > 0, "File is empty: " + path);

	fileSize = static_cast<int>(size);
	std::vector<uint32_t> words((static_cast<size_t>(fileSize) + 3) / 4);
	file.seekg(0, std::ios::beg);
	file.read(reinterpret_cast<char *>(words.data()), static_cast<std::streamsize>(size));
	require(file.good(), "Cannot read file: " + path);
	return words;
}

void requireFinite(const std::vector<float> &values, const std::string &name) {
	for(size_t i = 0; i < values.size(); ++i)
		require(std::isfinite(values[i]), name + " contains a non-finite value");
}

std::vector<Point> pointsFrom(const std::vector<float> &values) {
	require(values.size() % 3 == 0, "Position buffer is not a sequence of 3D points");
	std::vector<Point> points(values.size() / 3);
	for(size_t i = 0; i < points.size(); ++i)
		points[i] = Point{{values[i * 3], values[i * 3 + 1], values[i * 3 + 2]}};
	return points;
}

std::vector<Triangle> trianglesFrom(const std::vector<Point> &points,
									const std::vector<uint32_t> &indices) {
	require(indices.size() % 3 == 0, "Index buffer is not a sequence of triangles");
	std::vector<Triangle> triangles(indices.size() / 3);
	for(size_t i = 0; i < triangles.size(); ++i) {
		for(size_t k = 0; k < 3; ++k) {
			require(indices[i * 3 + k] < points.size(), "Triangle index is out of range");
			triangles[i][k] = points[indices[i * 3 + k]];
		}
		std::sort(triangles[i].begin(), triangles[i].end());
	}
	std::sort(triangles.begin(), triangles.end());
	return triangles;
}

void hashByte(uint64_t &hash, unsigned char byte) {
	hash ^= byte;
	hash *= 1099511628211ull;
}

void hashInteger(uint64_t &hash, uint64_t value) {
	for(unsigned int i = 0; i < 8; ++i)
		hashByte(hash, static_cast<unsigned char>(value >> (i * 8)));
}

void hashString(uint64_t &hash, const std::string &value) {
	hashInteger(hash, value.size());
	for(size_t i = 0; i < value.size(); ++i)
		hashByte(hash, static_cast<unsigned char>(value[i]));
}

uint64_t referenceSignature(const crt::Decoder &decoder,
							const std::vector<float> &positions,
							const std::vector<float> &uvs,
							const std::vector<uint32_t> &indices) {
	uint64_t hash = 14695981039346656037ull;
	hashInteger(hash, decoder.nvert);
	hashInteger(hash, decoder.nface);

	const float positionStep = decoder.data.find("position")->second->q;
	const float uvStep = decoder.data.find("uv")->second->q;
	for(size_t i = 0; i < positions.size(); ++i)
		hashInteger(hash, static_cast<uint64_t>(static_cast<int64_t>(
			std::llround(positions[i] / positionStep))));
	for(size_t i = 0; i < uvs.size(); ++i)
		hashInteger(hash, static_cast<uint64_t>(static_cast<int64_t>(
			std::llround(uvs[i] / uvStep))));
	for(size_t i = 0; i < indices.size(); ++i)
		hashInteger(hash, indices[i]);

	hashInteger(hash, decoder.index.groups.size());
	for(size_t i = 0; i < decoder.index.groups.size(); ++i) {
		const crt::Group &group = decoder.index.groups[i];
		hashInteger(hash, group.end);
		for(std::map<std::string, std::string>::const_iterator it = group.properties.begin();
			it != group.properties.end(); ++it) {
			hashString(hash, it->first);
			hashString(hash, it->second);
		}
	}
	return hash;
}

void testReferenceDecode(const std::string &path) {
	int fileSize = 0;
	std::vector<uint32_t> bytes = readFile(path, fileSize);
	crt::Decoder decoder(fileSize, reinterpret_cast<const unsigned char *>(bytes.data()));

	require(decoder.nvert == 3671, "Reference vertex count changed");
	require(decoder.nface == 6228, "Reference face count changed");
	require(decoder.hasAttr("position"), "Reference has no positions");
	require(decoder.hasAttr("normal"), "Reference has no normals");
	require(decoder.hasAttr("uv"), "Reference has no texture coordinates");
	require(decoder.exif["mtllib"] == "./avatar.mtl", "Reference material metadata changed");

	std::vector<float> positions(decoder.nvert * 3);
	std::vector<float> normals(decoder.nvert * 3);
	std::vector<float> uvs(decoder.nvert * 2);
	std::vector<uint32_t> indices(decoder.nface * 3);
	require(decoder.setPositions(positions.data()), "Could not set reference positions");
	require(decoder.setNormals(normals.data()), "Could not set reference normals");
	require(decoder.setUvs(uvs.data()), "Could not set reference texture coordinates");
	decoder.setIndex(indices.data());
	decoder.decode();

	requireFinite(positions, "Reference positions");
	requireFinite(normals, "Reference normals");
	requireFinite(uvs, "Reference texture coordinates");
	for(size_t i = 0; i < indices.size(); ++i)
		require(indices[i] < decoder.nvert, "Reference contains an out-of-range index");
	for(size_t i = 0; i < normals.size(); i += 3) {
		const float length = std::sqrt(normals[i] * normals[i] +
			normals[i + 1] * normals[i + 1] + normals[i + 2] * normals[i + 2]);
		require(length > 0.9f && length < 1.1f, "Reference contains a non-unit normal");
	}

	require(!decoder.index.groups.empty(), "Reference has no face groups");
	uint32_t previousEnd = 0;
	for(size_t i = 0; i < decoder.index.groups.size(); ++i) {
		require(decoder.index.groups[i].end >= previousEnd, "Reference groups are not ordered");
		require(decoder.index.groups[i].end <= decoder.nface, "Reference group exceeds face count");
		previousEnd = decoder.index.groups[i].end;
	}
	require(previousEnd == decoder.nface, "Reference groups do not cover all faces");

	const uint64_t signature = referenceSignature(decoder, positions, uvs, indices);
	const uint64_t expectedSignature = 9967679200443933459ull;
	require(signature == expectedSignature,
		"Reference decoded-data signature changed: " + std::to_string(signature));
}

void testPointCloudRoundTrip() {
	const std::vector<float> input = {
		-1.0f, 0.0f, 0.5f,
		 0.0f, 0.5f, 0.25f,
		 1.0f, 1.0f, 0.0f,
		 0.25f, 0.75f, 0.5f
	};
	crt::Encoder encoder(4);
	require(encoder.addPositions(input.data(), 0.25f), "Could not add point-cloud positions");
	encoder.encode();

	crt::Decoder decoder(static_cast<int>(encoder.stream.size()), encoder.stream.data());
	require(decoder.nvert == 4 && decoder.nface == 0, "Point-cloud counts changed");
	std::vector<float> positions(decoder.nvert * 3);
	require(decoder.setPositions(positions.data()), "Could not set point-cloud positions");
	decoder.decode();
	requireFinite(positions, "Decoded point-cloud positions");

	std::vector<Point> expected = pointsFrom(input);
	std::vector<Point> actual = pointsFrom(positions);
	std::sort(expected.begin(), expected.end());
	std::sort(actual.begin(), actual.end());
	require(actual == expected, "Point-cloud positions did not round-trip");
}

void testMeshRoundTrip() {
	const std::vector<float> inputPositions = {
		0.0f, 0.0f, 0.0f,
		1.0f, 0.0f, 0.0f,
		1.0f, 1.0f, 0.0f,
		0.0f, 1.0f, 0.0f
	};
	const std::vector<uint32_t> inputIndices = {0, 1, 2, 0, 2, 3};
	crt::Encoder encoder(4, 2);
	std::map<std::string, std::string> properties;
	properties["material"] = "test-material";
	encoder.addGroup(2, properties);
	require(encoder.addPositions(inputPositions.data(), inputIndices.data(), 0.25f),
		"Could not add mesh positions");
	encoder.encode();

	crt::Decoder decoder(static_cast<int>(encoder.stream.size()), encoder.stream.data());
	require(decoder.nvert == 4 && decoder.nface == 2, "Mesh counts changed");
	std::vector<float> positions(decoder.nvert * 3);
	std::vector<uint32_t> indices(decoder.nface * 3);
	require(decoder.setPositions(positions.data()), "Could not set mesh positions");
	decoder.setIndex(indices.data());
	decoder.decode();
	requireFinite(positions, "Decoded mesh positions");
	require(trianglesFrom(pointsFrom(positions), indices) ==
		trianglesFrom(pointsFrom(inputPositions), inputIndices),
		"Mesh triangles did not round-trip");
	require(decoder.index.groups.size() == 1, "Mesh group count changed");
	require(decoder.index.groups[0].end == 2, "Mesh group boundary changed");
	require(decoder.index.groups[0].properties["material"] == "test-material",
		"Mesh group properties changed");
}

}

int main(int argc, char **argv) {
	if(argc != 2) {
		std::cerr << "Usage: corto_codec_tests <reference.crt>" << std::endl;
		return 2;
	}

	try {
		testReferenceDecode(argv[1]);
		testPointCloudRoundTrip();
		testMeshRoundTrip();
		std::cout << "All codec tests passed" << std::endl;
		return 0;
	} catch(const std::exception &error) {
		std::cerr << "Codec test failed: " << error.what() << std::endl;
	} catch(const char *error) {
		std::cerr << "Codec test failed: " << error << std::endl;
	}
	return 1;
}
