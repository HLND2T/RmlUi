#include "../Common/TestsInterface.h"
#include "../Common/TestsShell.h"
#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <doctest.h>

using namespace Rml;

namespace {

// Records the alpha of what is rendered into each layer, and which layers are saved as mask images.
class MaskImageRenderInterface : public TestsRenderInterface {
public:
	CompiledGeometryHandle CompileGeometry(Span<const Vertex> vertices, Span<const int> /*indices*/) override
	{
		alphas.push_back(vertices[0].colour.alpha);
		return CompiledGeometryHandle(alphas.size());
	}
	void ReleaseGeometry(CompiledGeometryHandle /*geometry*/) override {}

	void RenderGeometry(CompiledGeometryHandle geometry, Vector2f /*translation*/, TextureHandle /*texture*/) override
	{
		draws.push_back({top_layer, alphas[size_t(geometry) - 1]});
	}

	LayerHandle PushLayer() override { return ++top_layer; }
	void PopLayer() override { --top_layer; }
	void CompositeLayers(LayerHandle /*source*/, LayerHandle /*destination*/, BlendMode /*blend_mode*/,
		Span<const CompiledFilterHandle> /*filters*/) override
	{}
	CompiledFilterHandle SaveLayerAsMaskImage() override
	{
		mask_layers.push_back(top_layer);
		return CompiledFilterHandle(1);
	}
	void ReleaseFilter(CompiledFilterHandle /*filter*/) override {}

	void ClearRecords()
	{
		draws.clear();
		mask_layers.clear();
	}

	struct Draw {
		LayerHandle layer;
		int alpha;
	};

	Vector<Draw> draws;
	Vector<LayerHandle> mask_layers;

private:
	Vector<int> alphas;
	LayerHandle top_layer = 0;
};

} // namespace

static const String document_mask_image_rml = R"(
<rml>
<head>
	<style>
		body { width: 800px; height: 600px; }
		div {
			display: block; width: 100px; height: 100px; opacity: 0.5;
			decorator: horizontal-gradient(#f00 #f00);
			mask-image: horizontal-gradient(#000 #000);
		}
	</style>
</head>

<body>
<div id="masked"/>
</body>
</rml>
)";

TEST_CASE("mask_image.opacity")
{
	// The opacity of an element applies to its contents, and must not apply once more through its mask image.
	MaskImageRenderInterface render_interface;

	Context* context = TestsShell::GetContext(true, &render_interface);
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_mask_image_rml);
	REQUIRE(document);
	document->Show();

	auto CheckAlpha = [&](int expected_alpha) {
		render_interface.ClearRecords();
		context->Update();
		context->Render();

		REQUIRE(render_interface.draws.size() == 2);
		CHECK(render_interface.draws[0].layer == 1);
		CHECK(render_interface.draws[0].alpha == expected_alpha);

		REQUIRE(render_interface.mask_layers.size() == 1);
		CHECK(render_interface.mask_layers[0] == 2);
		CHECK(render_interface.draws[1].layer == 2);
		CHECK(render_interface.draws[1].alpha == 255);
	};

	CheckAlpha(127);

	document->GetElementById("masked")->SetProperty("opacity", "0.2");
	CheckAlpha(51);
	CHECK(document->GetElementById("masked")->GetComputedValues().opacity() == 0.2f);

	document->Close();

	TestsShell::ShutdownShell();
}
