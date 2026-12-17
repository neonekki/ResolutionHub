// Port of TTiledDisplayTopologyForm.
#include "editors.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/theme.h"

using namespace ui;

namespace {

class TiledDisplayTopologyEditor : public ItemEditor<TiledDisplayTopologyClass>
{
public:
	using ItemEditor::ItemEditor;
	std::string Title() override { return "Tiled Display Topology"; }
	float Width() override { return 680; }
	bool CanCommit() override { return item.IsValid(); }

	void Draw() override
	{
		TiledDisplayTopologyClass &t = item;
		int value;

		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(S(8), 0));
		if (ImGui::BeginTable("cols", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
		{
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);

			if (BeginCard("topology_id", "Topology ID"))
			{
				char text[TEXTSIZE];
				std::string str;
				long long serial;

				if (ImGui::BeginTable("id", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoPadOuterX))
				{
					ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, S(96));
					ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);

					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					Label("Vendor ID:");
					ImGui::TableSetColumnIndex(1);
					if (!t.GetVendorID(text, TEXTSIZE))
						text[0] = 0;
					// Accepts 3-letter PNP ID (v1) or 6-digit hex OUI, so HexField cannot be used.
					if (TextField("##vendor", text, 6, {true, t.IsValidVendorID(), true}, &str, -FLT_MIN))
						t.SetVendorID(str.c_str());

					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					Label("Product ID:");
					ImGui::TableSetColumnIndex(1);
					if (!t.GetProductID(text, TEXTSIZE))
						text[0] = 0;
					if (HexField("##product", text, 4, {true, t.IsValidProductID(), true}, &str, -FLT_MIN))
						t.SetProductID(str.c_str());

					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					Label("ID serial #:");
					ImGui::TableSetColumnIndex(1);
					if (DecimalField("##serial", t.GetSerialID(), 0, 10, {true, t.IsValidSerialID(), true}, &serial, -FLT_MIN))
						t.SetSerialID(serial);

					ImGui::EndTable();
				}
			}
			EndCard();
			ImGui::Spacing();

			if (BeginCard("enclosures", "Physical display enclosures"))
			{
				if (Radio("Single", t.GetPhysicalEnclosures() == 1))
					t.SetPhysicalEnclosures(1);
				if (Radio("Multiple", t.GetPhysicalEnclosures() == 0))
					t.SetPhysicalEnclosures(0);
			}
			EndCard();
			ImGui::Spacing();

			if (BeginCard("single_tile", "Single-tile behavior"))
			{
				if (Radio("Displayed at location", t.GetSingleTileBehavior() == 1))
					t.SetSingleTileBehavior(1);
				if (Radio("Scaled to fit display", t.GetSingleTileBehavior() == 2))
					t.SetSingleTileBehavior(2);
				if (Radio("Cloned to other tiles", t.GetSingleTileBehavior() == 3))
					t.SetSingleTileBehavior(3);
				if (Radio("Other", t.GetSingleTileBehavior() == 0))
					t.SetSingleTileBehavior(0);
			}
			EndCard();
			ImGui::Spacing();

			if (BeginCard("multiple_tile", "Multiple-tile behavior"))
			{
				if (Radio("Displayed at location", t.GetMultipleTileBehavior() == 1))
					t.SetMultipleTileBehavior(1);
				if (Radio("Other", t.GetMultipleTileBehavior() == 0))
					t.SetMultipleTileBehavior(0);
			}
			EndCard();

			ImGui::TableSetColumnIndex(1);

			if (BeginCard("tiles", "Number of tiles"))
			{
				if (IntField("##htiles", t.GetHTiles(), 2, {true, t.IsValidHTiles(), true}, &value, S(64)))
					t.SetHTiles(value);
				ImGui::SameLine();
				UnitLabel("x");
				ImGui::SameLine();
				if (IntField("##vtiles", t.GetVTiles(), 2, {true, t.IsValidVTiles(), true}, &value, S(64)))
					t.SetVTiles(value);
			}
			EndCard();
			ImGui::Spacing();

			if (BeginCard("location", "Tile location"))
			{
				if (IntField("##hloc", t.GetHLocation(), 2, {true, t.IsValidHLocation(), true}, &value, S(64)))
					t.SetHLocation(value);
				ImGui::SameLine();
				UnitLabel(",");
				ImGui::SameLine();
				if (IntField("##vloc", t.GetVLocation(), 2, {true, t.IsValidVLocation(), true}, &value, S(64)))
					t.SetVLocation(value);
			}
			EndCard();
			ImGui::Spacing();

			if (BeginCard("size", "Tile size"))
			{
				if (IntField("##hsize", t.GetHSize(), 5, {true, t.IsValidHSize(), true}, &value, S(88)))
					t.SetHSize(value);
				ImGui::SameLine();
				UnitLabel("x");
				ImGui::SameLine();
				if (IntField("##vsize", t.GetVSize(), 5, {true, t.IsValidVSize(), true}, &value, S(88)))
					t.SetVSize(value);
			}
			EndCard();
			ImGui::Spacing();

			if (BeginCard("bezel", "Bezel size in pixels"))
			{
				Label("Multiplier:");
				ImGui::SameLine();
				if (IntField("##mult", t.GetPixelMultiplier(), 3, {true, t.IsValidPixelMultiplier(), true}, &value, S(64)))
					t.SetPixelMultiplier(value);
				ImGui::SameLine();
				UnitLabel("/ 10");
				ImGui::Spacing();

				float avail = ImGui::GetContentRegionAvail().x;
				float fieldW = S(64);
				float fieldH = ImGui::GetFrameHeight();
				float diagW = avail < S(224) ? avail : S(224);
				ImVec2 origin = ImGui::GetCursorScreenPos();
				float leftX = origin.x + (avail - diagW) * 0.5f;
				float centerX = leftX + (diagW - fieldW) * 0.5f;
				float rightX = leftX + diagW - fieldW;
				float gapY = S(24);
				float topY = origin.y;
				float midY = topY + fieldH + gapY;
				float botY = midY + fieldH + gapY;

				// Frame matching VCL's TShape rectangle, broken around the four bezel inputs.
				float rx0 = leftX + fieldW * 0.5f;
				float rx1 = rightX + fieldW * 0.5f;
				float ry0 = topY + fieldH * 0.5f;
				float ry1 = botY + fieldH * 0.5f;
				float pad = S(4);
				if (centerX - pad > rx0 && midY - pad > ry0)
				{
					ImDrawList *dl = ImGui::GetWindowDrawList();
					ImU32 col = ImGui::GetColorU32(Colors().controlBorderStrong);
					float thick = S(2);
					ImVec2 tl[3] = {ImVec2(rx0, midY - pad), ImVec2(rx0, ry0), ImVec2(centerX - pad, ry0)};
					ImVec2 tr[3] = {ImVec2(centerX + fieldW + pad, ry0), ImVec2(rx1, ry0), ImVec2(rx1, midY - pad)};
					ImVec2 br[3] = {ImVec2(rx1, midY + fieldH + pad), ImVec2(rx1, ry1), ImVec2(centerX + fieldW + pad, ry1)};
					ImVec2 bl[3] = {ImVec2(centerX - pad, ry1), ImVec2(rx0, ry1), ImVec2(rx0, midY + fieldH + pad)};
					dl->AddPolyline(tl, 3, col, ImDrawFlags_None, thick);
					dl->AddPolyline(tr, 3, col, ImDrawFlags_None, thick);
					dl->AddPolyline(br, 3, col, ImDrawFlags_None, thick);
					dl->AddPolyline(bl, 3, col, ImDrawFlags_None, thick);
				}

				ImGui::SetCursorScreenPos(ImVec2(centerX, topY));
				if (IntField("##top", t.GetTopBezelSize(), 3, {true, t.IsValidTopBezelSize(), true}, &value, fieldW))
					t.SetTopBezelSize(value);

				ImGui::SetCursorScreenPos(ImVec2(leftX, midY));
				if (IntField("##left", t.GetLeftBezelSize(), 3, {true, t.IsValidLeftBezelSize(), true}, &value, fieldW))
					t.SetLeftBezelSize(value);

				ImGui::SetCursorScreenPos(ImVec2(rightX, midY));
				if (IntField("##right", t.GetRightBezelSize(), 3, {true, t.IsValidRightBezelSize(), true}, &value, fieldW))
					t.SetRightBezelSize(value);

				ImGui::SetCursorScreenPos(ImVec2(centerX, botY));
				if (IntField("##bottom", t.GetBottomBezelSize(), 3, {true, t.IsValidBottomBezelSize(), true}, &value, fieldW))
					t.SetBottomBezelSize(value);
			}
			EndCard();

			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
};

} // namespace

void OpenTiledDisplayTopologyEditor(const TiledDisplayTopologyClass &item, OnOk<TiledDisplayTopologyClass> onOk)
{
	PushEditor(std::make_unique<TiledDisplayTopologyEditor>(item, std::move(onOk)));
}
