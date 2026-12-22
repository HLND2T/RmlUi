#include "../Common/TestsInterface.h"
#include "../Common/TestsShell.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Geometry.h>
#include <RmlUi/Core/MeshUtilities.h>
#include <RmlUi/Core/RenderManager.h>
#include <doctest.h>

using namespace Rml;

namespace {

// Records how the clip mask and the scissor region apply to what is rendered.
class ClipMaskRenderInterface : public TestsRenderInterface {
public:
	CompiledGeometryHandle CompileGeometry(Span<const Vertex> vertices, Span<const int> /*indices*/) override
	{
		if (fail_compile_geometry)
			return {};

		Vector<Vector2f> positions;
		for (const Vertex& vertex : vertices)
			positions.push_back(vertex.position);

		geometries.push_back(std::move(positions));
		return CompiledGeometryHandle(geometries.size());
	}
	void ReleaseGeometry(CompiledGeometryHandle /*geometry*/) override {}

	void RenderGeometry(CompiledGeometryHandle /*geometry*/, Vector2f /*translation*/, TextureHandle /*texture*/) override
	{
		draws.push_back({clip_mask_enabled, scissor_enabled, scissor_region});
	}

	void EnableScissorRegion(bool enable) override { scissor_enabled = enable; }
	void SetScissorRegion(Rectanglei region) override { scissor_region = region; }

	void EnableClipMask(bool enable) override { clip_mask_enabled = enable; }
	void RenderToClipMask(ClipMaskOperation operation, CompiledGeometryHandle geometry, Vector2f /*translation*/) override
	{
		masks.push_back({operation, geometries[size_t(geometry) - 1]});
	}

	LayerHandle PushLayer() override { return ++num_layers; }
	void PopLayer() override { --num_layers; }
	void CompositeLayers(LayerHandle source, LayerHandle destination, BlendMode /*blend_mode*/, Span<const CompiledFilterHandle> /*filters*/) override
	{
		composites.push_back({source, destination, clip_mask_enabled});
	}

	void ClearRecords()
	{
		draws.clear();
		masks.clear();
		composites.clear();
	}

	struct Draw {
		bool clip_mask_enabled;
		bool scissor_enabled;
		Rectanglei scissor_region;
	};
	struct Mask {
		ClipMaskOperation operation;
		Vector<Vector2f> positions;
	};
	struct Composite {
		LayerHandle source;
		LayerHandle destination;
		bool clip_mask_enabled;
	};

	Vector<Draw> draws;
	Vector<Mask> masks;
	Vector<Composite> composites;

	bool clip_mask_enabled = false;
	bool fail_compile_geometry = false;

private:
	Vector<Vector<Vector2f>> geometries;
	LayerHandle num_layers = 0;
	bool scissor_enabled = false;
	Rectanglei scissor_region;
};

} // namespace

static const String document_backdrop_filter_rml = R"(
<rml>
<head>
	<style>
		body { width: 800px; height: 600px; }
		div { display: block; width: 100px; height: 100px; }
		#clip { border-radius: 10px; overflow: hidden; }
		#clip div { background: #f00; }
		#backdrop { backdrop-filter: blur(5px); }
		#backdrop.rounded { border-radius: 10px; }
	</style>
</head>

<body>
<div id="clip"><div/></div>
<div id="backdrop"/>
</body>
</rml>
)";

TEST_CASE("clip_mask.backdrop_filter")
{
	// The clip mask of an element rendered before must not apply when reading the backdrop, only the element's own clip
	// mask when compositing the result.
	ClipMaskRenderInterface render_interface;

	Context* context = TestsShell::GetContext(true, &render_interface);
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_backdrop_filter_rml);
	REQUIRE(document);
	document->Show();

	bool rounded = false;

	SUBCASE("rectangular") {}
	SUBCASE("rounded")
	{
		rounded = true;
	}

	document->GetElementById("backdrop")->SetClass("rounded", rounded);

	context->Update();
	context->Render();

	REQUIRE(render_interface.composites.size() == 2);

	const auto& read_backdrop = render_interface.composites[0];
	CHECK(read_backdrop.source == 0);
	CHECK(read_backdrop.destination == 1);
	CHECK(!read_backdrop.clip_mask_enabled);

	const auto& write_result = render_interface.composites[1];
	CHECK(write_result.source == 1);
	CHECK(write_result.destination == 0);
	CHECK(write_result.clip_mask_enabled == rounded);

	document->Close();

	TestsShell::ShutdownShell();
}

TEST_CASE("clip_mask.backdrop_filter_changed_shape")
{
	// The backdrop is rendered before the element's background, it must use the element's new shape already in the first
	// frame after a change.
	ClipMaskRenderInterface render_interface;

	Context* context = TestsShell::GetContext(true, &render_interface);
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_backdrop_filter_rml);
	REQUIRE(document);
	document->Show();

	Element* backdrop = document->GetElementById("backdrop");
	backdrop->SetClass("rounded", true);

	const auto render_backdrop_mask = [&] {
		render_interface.ClearRecords();
		context->Update();
		context->Render();
		REQUIRE(!render_interface.masks.empty());
		return render_interface.masks.back().positions;
	};

	render_backdrop_mask();
	const Vector<Vector2f> initial_mask = render_backdrop_mask();

	SUBCASE("border_radius")
	{
		backdrop->SetProperty("border-radius", "40px");
	}
	SUBCASE("width")
	{
		backdrop->SetProperty("width", "200px");
	}

	const Vector<Vector2f> first_mask = render_backdrop_mask();
	const Vector<Vector2f> second_mask = render_backdrop_mask();

	CHECK(first_mask != initial_mask);
	CHECK(first_mask == second_mask);

	document->Close();

	TestsShell::ShutdownShell();
}

static const String document_transformed_clip_rml = R"(
<rml>
<head>
	<style>
		body { width: 800px; height: 600px; }
		div { display: block; width: 100px; height: 100px; }
		#outer.rounded { border-radius: 10px; overflow: hidden; }
		#clip { clip: always; transform: rotate(30deg); }
		#content { background: #f00; }
	</style>
</head>

<body>
<div id="outer"><div id="clip"><div id="content"/></div></div>
</body>
</rml>
)";

TEST_CASE("clip_mask.transformed_empty_area")
{
	// An empty area has no geometry for a clip mask, but must still clip all of its content.
	ClipMaskRenderInterface render_interface;

	Context* context = TestsShell::GetContext(true, &render_interface);
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_transformed_clip_rml);
	REQUIRE(document);
	document->Show();

	bool nested = false;
	String empty_dimension;

	SUBCASE("not_empty") {}
	SUBCASE("width")
	{
		empty_dimension = "width";
	}
	SUBCASE("height")
	{
		empty_dimension = "height";
	}
	SUBCASE("nested")
	{
		empty_dimension = "width";
		nested = true;
	}

	document->GetElementById("outer")->SetClass("rounded", nested);
	if (!empty_dimension.empty())
		document->GetElementById("clip")->SetProperty(empty_dimension, "0px");

	context->Update();
	context->Render();

	REQUIRE(render_interface.draws.size() == 1);
	const auto& content = render_interface.draws.front();

	if (empty_dimension.empty())
	{
		CHECK(content.clip_mask_enabled);
		CHECK(!content.scissor_enabled);
	}
	else
	{
		CHECK(content.scissor_enabled);
		CHECK(content.scissor_region.Width() * content.scissor_region.Height() == 0);
	}

	document->Close();

	TestsShell::ShutdownShell();
}

TEST_CASE("clip_mask.failed_geometry")
{
	// Geometry that fails to compile must not leave the previous mask in use.
	ClipMaskRenderInterface render_interface;

	Context* context = TestsShell::GetContext(true, &render_interface);
	REQUIRE(context);

	RenderManager& render_manager = context->GetRenderManager();

	const auto make_geometry = [&] {
		Mesh mesh;
		MeshUtilities::GenerateQuad(mesh, Vector2f(0, 0), Vector2f(100, 100), ColourbPremultiplied(255));
		return render_manager.MakeGeometry(std::move(mesh));
	};

	{
		Geometry previous = make_geometry();
		Geometry failed = make_geometry();
		Geometry inner = make_geometry();

		// Compiles both, so that only the remaining geometry can fail.
		render_manager.SetClipMask(ClipMaskOperation::Set, &inner, {});
		render_manager.SetClipMask(ClipMaskOperation::Set, &previous, {});
		CHECK(render_interface.clip_mask_enabled);

		render_interface.ClearRecords();
		render_interface.fail_compile_geometry = true;
		TestsShell::SetNumExpectedWarnings(1);

		SUBCASE("only")
		{
			render_manager.SetClipMask(ClipMaskOperation::Set, &failed, {});
			CHECK(render_interface.masks.empty());
			CHECK(!render_interface.clip_mask_enabled);
		}
		SUBCASE("intersected")
		{
			render_manager.SetClipMask({
				ClipMaskGeometry{ClipMaskOperation::Set, &failed, {}, nullptr},
				ClipMaskGeometry{ClipMaskOperation::Intersect, &inner, {}, nullptr},
			});
			REQUIRE(render_interface.masks.size() == 1);
			CHECK(render_interface.masks.front().operation == ClipMaskOperation::Set);
			CHECK(render_interface.clip_mask_enabled);
		}

		render_manager.ResetState();
	}

	TestsShell::ShutdownShell();
}
