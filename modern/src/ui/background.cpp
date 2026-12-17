#include "background.h"
#include <cmath>
#include <cstdlib>
#include <vector>
#include "app.h"
#include "theme.h"

namespace ui {

namespace {

struct Point
{
	float x, y;   // 0..1 of the surface
	float vx, vy; // surface fractions per second
};

std::vector<Point> points;
double lastTime = -1;

float Random(float lo, float hi) { return lo + (hi - lo) * (float)rand() / RAND_MAX; }

void Seed(int count)
{
	points.resize(count);
	for (Point &p : points)
	{
		float angle = Random(0, 6.2832f), speed = Random(0.004f, 0.012f);
		p = {Random(0, 1), Random(0, 1), cosf(angle) * speed, sinf(angle) * speed};
	}
}

} // namespace

void DrawWebBackground(ImDrawList *dl, ImVec2 size, ImVec2 mouse, double time)
{
	const Palette &c = Colors();
	float scale = Dpi();
	// About one point per 14000 pxÂ² at 100% scale, capped so the O(nÂ²) linking stays cheap.
	int wanted = (int)(size.x * size.y / (14000.0f * scale * scale));
	wanted = wanted < 30 ? 30 : wanted > 160 ? 160 : wanted;
	if ((int)points.size() != wanted)
		Seed(wanted);

	float dt = lastTime < 0 ? 0 : (float)(time - lastTime);
	dt = dt > 0.1f ? 0.1f : dt;
	lastTime = time;
	for (Point &p : points)
	{
		p.x += p.vx * dt;
		p.y += p.vy * dt;
		if (p.x < -0.05f || p.x > 1.05f) p.vx = -p.vx;
		if (p.y < -0.05f || p.y > 1.05f) p.vy = -p.vy;
	}

	// Screen positions; points closeness the cursor lean toward it.
	float reach = 220 * scale, link = 150 * scale;
	bool hasMouse = mouse.x >= 0 && mouse.y >= 0;
	std::vector<ImVec2> at(points.size());
	std::vector<float> glow(points.size());
	for (size_t i = 0; i < points.size(); i++)
	{
		ImVec2 p(points[i].x * size.x, points[i].y * size.y);
		float g = 0;
		if (hasMouse)
		{
			float dx = mouse.x - p.x, dy = mouse.y - p.y, d = sqrtf(dx * dx + dy * dy);
			if (d < reach)
			{
				g = 1 - d / reach;
				p.x += dx * g * 0.18f;
				p.y += dy * g * 0.18f;
			}
		}
		at[i] = p;
		glow[i] = g;
	}

	ImVec4 line = c.accent;
	float base = c.oled ? 0.16f : c.dark ? 0.12f : 0.14f;
	for (size_t i = 0; i < at.size(); i++)
		for (size_t j = i + 1; j < at.size(); j++)
		{
			float dx = at[i].x - at[j].x, dy = at[i].y - at[j].y, d2 = dx * dx + dy * dy;
			if (d2 > link * link)
				continue;
			float closeness = 1 - sqrtf(d2) / link;
			float a = closeness * (base + (glow[i] + glow[j]) * 0.30f);
			dl->AddLine(at[i], at[j], ImGui::GetColorU32(ImVec4(line.x, line.y, line.z, a)), (1 + (glow[i] + glow[j]) * 0.4f) * scale);
		}
	for (size_t i = 0; i < at.size(); i++)
		dl->AddCircleFilled(at[i], (1.4f + glow[i] * 1.6f) * scale, ImGui::GetColorU32(ImVec4(line.x, line.y, line.z, base * 2.2f + glow[i] * 0.5f)), 8);
}

void Glass(ImDrawList *dl, ImVec2 a, ImVec2 b, ImVec4 tint, float rounding, ImDrawFlags flags)
{
	if (ImTextureID blurred = AppBackground(true))
	{
		ImVec2 screen = ImGui::GetIO().DisplaySize;
		ImVec2 uv0(a.x / screen.x, a.y / screen.y), uv1(b.x / screen.x, b.y / screen.y);
		// Four slightly offset taps of the low-resolution mip smooth out its bilinear blockiness.
		float o = 6 * Dpi();
		const ImVec2 taps[] = {{-o, -o}, {o, -o}, {-o, o}, {o, o}};
		// Alphas 1, 1/2, 1/3, 1/4 layered in order give an equal-weight average of the taps.
		const int alpha[] = {255, 128, 85, 64};
		for (int i = 0; i < 4; i++)
		{
			ImVec2 du(taps[i].x / screen.x, taps[i].y / screen.y);
			dl->AddImageRounded(blurred, a, b, ImVec2(uv0.x + du.x, uv0.y + du.y), ImVec2(uv1.x + du.x, uv1.y + du.y), IM_COL32(255, 255, 255, alpha[i]), rounding, flags);
		}
	}
	dl->AddRectFilled(a, b, ImGui::GetColorU32(tint), rounding, flags);
}

} // namespace ui
