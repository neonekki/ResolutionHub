#include "background.h"
#include <cmath>
#include <cstdlib>
#include <vector>
#include "theme.h"

namespace ui {

namespace {

struct Point
{
	float x, y;   // 0..1 of the surface
	float vx, vy; // pixels per second at 100% scale
};

std::vector<Point> points;
double lastTime = -1;

float Random(float lo, float hi) { return lo + (hi - lo) * (float)rand() / RAND_MAX; }

void Seed(int count)
{
	points.resize(count);
	for (Point &p : points)
	{
		float angle = Random(0, 6.2832f), speed = Random(8, 12);
		p = {Random(0, 1), Random(0, 1), cosf(angle) * speed, sinf(angle) * speed};
	}
}

} // namespace

void DrawWebBackground(ImDrawList *dl, ImVec2 size, ImVec2 mouse, double time)
{
	const Palette &c = Colors();
	float scale = Dpi();
	// About one point per 22000 px2 at 100% scale, capped so the O(n2) linking stays cheap.
	int wanted = (int)(size.x * size.y / (22000.0f * scale * scale));
	wanted = wanted > 90 ? 90 : wanted;
	if ((int)points.size() != wanted)
		Seed(wanted);

	float dt = lastTime < 0 ? 0 : (float)(time - lastTime);
	dt = dt > 0.1f ? 0.1f : dt;
	lastTime = time;
	for (Point &p : points)
	{
		p.x += p.vx * scale * dt / size.x;
		p.y += p.vy * scale * dt / size.y;
		if (p.x < -0.05f) p.vx = fabsf(p.vx);
		if (p.x > 1.05f) p.vx = -fabsf(p.vx);
		if (p.y < -0.05f) p.vy = fabsf(p.vy);
		if (p.y > 1.05f) p.vy = -fabsf(p.vy);
	}

	// Screen positions; points close to the cursor lean toward it.
	float reach = 220 * scale, link = 140 * scale;
	bool hasMouse = mouse.x >= 0 && mouse.y >= 0;
	std::vector<ImVec2> at(points.size());
	for (size_t i = 0; i < points.size(); i++)
	{
		ImVec2 p(points[i].x * size.x, points[i].y * size.y);
		float dx = mouse.x - p.x, dy = mouse.y - p.y, d = sqrtf(dx * dx + dy * dy);
		if (hasMouse && d < reach)
		{
			float pull = (1 - d / reach) * 0.18f;
			p.x += dx * pull;
			p.y += dy * pull;
		}
		at[i] = p;
	}

	for (size_t i = 0; i < at.size(); i++)
		for (size_t j = i + 1; j < at.size(); j++)
		{
			float dx = at[i].x - at[j].x, dy = at[i].y - at[j].y, d2 = dx * dx + dy * dy;
			if (d2 > link * link)
				continue;
			float a = (1 - sqrtf(d2) / link) * 0.07f;
			dl->AddLine(at[i], at[j], ImGui::GetColorU32(ImVec4(c.accent.x, c.accent.y, c.accent.z, a)), scale);
		}
	for (const ImVec2 &p : at)
		dl->AddCircleFilled(p, 1.2f * scale, ImGui::GetColorU32(ImVec4(c.accent.x, c.accent.y, c.accent.z, 0.14f)), 8);
}

} // namespace ui
