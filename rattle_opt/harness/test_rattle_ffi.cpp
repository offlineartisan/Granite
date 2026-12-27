/* SPDX-License-Identifier: MIT */
#include "granite_rattle.h"
#include "simd.hpp"
#include "frustum.hpp"
#include "transforms.hpp"
#include "muglm/muglm_impl.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>

using namespace Granite;

static void check_case(const char *label, const vec4 planes[6], const std::vector<AABB> &aabbs, bool check_slow)
{
	const size_t n = aabbs.size();
	float px[6], py[6], pz[6], pw[6];
	for (int i = 0; i < 6; i++)
	{
		px[i] = planes[i].x;
		py[i] = planes[i].y;
		pz[i] = planes[i].z;
		pw[i] = planes[i].w;
	}

	std::vector<float> lx(n), ly(n), lz(n), lw(n), hx(n), hy(n), hz(n), hw(n);
	for (size_t i = 0; i < n; i++)
	{
		lx[i] = aabbs[i].get_minimum4().x;
		ly[i] = aabbs[i].get_minimum4().y;
		lz[i] = aabbs[i].get_minimum4().z;
		lw[i] = aabbs[i].get_minimum4().w;
		hx[i] = aabbs[i].get_maximum4().x;
		hy[i] = aabbs[i].get_maximum4().y;
		hz[i] = aabbs[i].get_maximum4().z;
		hw[i] = aabbs[i].get_maximum4().w;
	}

	std::vector<uint32_t> out_base(n, 0xdeadbeefu), out_opt(n, 0xdeadbeefu);
	granite_frustum_cull_batch_base(
		px, 6, py, 6, pz, 6, pw, 6,
		lx.data(), n, ly.data(), n, lz.data(), n, lw.data(), n,
		hx.data(), n, hy.data(), n, hz.data(), n, hw.data(), n,
		out_base.data(), n);
	granite_frustum_cull_batch_opt(
		px, 6, py, 6, pz, 6, pw, 6,
		lx.data(), n, ly.data(), n, lz.data(), n, lw.data(), n,
		hx.data(), n, hy.data(), n, hz.data(), n, hw.data(), n,
		out_opt.data(), n);

	for (size_t i = 0; i < n; i++)
	{
		uint32_t native = SIMD::frustum_cull(aabbs[i], planes) ? 1u : 0u;
		if (out_base[i] != out_opt[i] || out_base[i] != native)
		{
			fprintf(stderr, "FAIL [%s] idx=%zu base=%u opt=%u native=%u\n",
			        label, i, out_base[i], out_opt[i], native);
			std::exit(1);
		}
		if (check_slow)
		{
			// Exact match expected on dyadic/ortho/edge cases.
			uint32_t slow = 1u;
			for (int p = 0; p < 6; p++)
			{
				bool any = false;
				for (unsigned c = 0; c < 8; c++)
				{
					if (dot(vec4(aabbs[i].get_corner(c), 1.0f), planes[p]) >= 0.0f)
					{
						any = true;
						break;
					}
				}
				if (!any) { slow = 0u; break; }
			}
			if (native != slow)
			{
				fprintf(stderr, "FAIL [%s] slow mismatch idx=%zu native=%u slow=%u\n",
				        label, i, native, slow);
				std::exit(1);
			}
		}
	}
	printf("PASS [%s] (%zu AABBs): base == opt == native%s\n", label, n, check_slow ? " == slow" : "");
}

int main()
{
	// 1. Ortho frustum with exact -0.0f near-plane touch + tail sizes (10 AABBs).
	{
		mat4 m = ortho(-1.0f, 1.0f, -1.0f, 1.0f, 0.0f, 10.0f);
		Frustum f;
		f.build_planes(inverse(m));
		std::vector<AABB> boxes = {
			AABB(vec3(-0.5f, -0.5f, 0.0f), vec3(0.5f, 0.5f, 0.0f)), // exact -0.0f!
			AABB(vec3(2.0f, 0.0f, -5.0f), vec3(3.0f, 1.0f, -1.0f)),
			AABB(vec3(-0.2f, -0.2f, -5.0f), vec3(0.2f, 0.2f, -1.0f)),
			AABB(vec3(0.0f, 0.0f, -10.0f), vec3(0.0f, 0.0f, 0.0f)),
			AABB(vec3(-1.0f, -1.0f, 0.0f), vec3(-0.5f, -0.5f, 0.0f)), // exact -0.0f!
			AABB(vec3(-0.5f, -0.5f, -10.0f), vec3(0.5f, 0.5f, -10.0f)),
			AABB(vec3(-0.5f, -0.5f, -11.0f), vec3(0.5f, 0.5f, -10.5f)),
			AABB(vec3(-0.25f, -0.25f, -2.0f), vec3(0.25f, 0.25f, -1.0f)),
			AABB(vec3(-0.5f, -0.5f, 0.0f), vec3(-0.1f, -0.1f, 0.0f)), // tail -0.0f
			AABB(vec3(-5.0f, 0.0f, -5.0f), vec3(-2.0f, 1.0f, -1.0f)), // tail outside
		};
		check_case("ortho-neg-zero-10", f.get_planes(), boxes, true);
	}

	// 2. NaN plane (+qNaN and -qNaN).
	{
		float qnan = std::numeric_limits<float>::quiet_NaN();
		vec4 nan_planes[6] = {
			vec4(qnan, 0.0f, 0.0f, 0.0f),
			vec4(0.0f, 0.0f, 0.0f, 1.0f),
			vec4(0.0f, 0.0f, 0.0f, 1.0f),
			vec4(0.0f, 0.0f, 0.0f, 1.0f),
			vec4(0.0f, 0.0f, 0.0f, 1.0f),
			vec4(0.0f, 0.0f, 0.0f, 1.0f),
		};
		std::vector<AABB> boxes(9, AABB(vec3(-1.0f), vec3(1.0f)));
		check_case("nan-plane-9", nan_planes, boxes, true);
	}

	// 3. Large perspective frustum sweep (4099 AABBs: non-multiple-of-8 tail).
	{
		mat4 m = projection(0.4f, 1.0f, 0.1f, 5.0f);
		Frustum f;
		f.build_planes(inverse(m));
		std::vector<AABB> boxes;
		boxes.reserve(4099);
		for (int i = 0; i < 4099; i++)
		{
			float x = float((i % 16) - 8) * 0.35f;
			float y = float(((i / 16) % 16) - 8) * 0.35f;
			float z = float((i / 256) - 8) * 0.45f - 2.0f;
			boxes.emplace_back(vec3(x, y, z) - 0.15f, vec3(x, y, z) + 0.15f);
		}
		check_case("perspective-4099", f.get_planes(), boxes, false);
	}

	return 0;
}
