#include "../Common/TestsInterface.h"
#include "../Common/TestsShell.h"
#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Decorator.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/PropertyDefinition.h>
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

// Records the opacity that its element has when generating data and rendering.
class OpacityDecorator : public Decorator {
public:
	explicit OpacityDecorator(Vector<float>& opacities) : opacities(opacities) {}

	DecoratorDataHandle GenerateElementData(Element* element, BoxArea /*paint_area*/) const override
	{
		opacities.push_back(element->GetComputedValues().opacity());
		return DecoratorDataHandle(1);
	}
	void ReleaseElementData(DecoratorDataHandle /*element_data*/) const override {}

	void RenderElement(Element* element, DecoratorDataHandle /*element_data*/) const override
	{
		opacities.push_back(element->GetComputedValues().opacity());
	}

private:
	Vector<float>& opacities;
};

class OpacityDecoratorInstancer : public DecoratorInstancer {
public:
	OpacityDecoratorInstancer()
	{
		RegisterProperty("value", "0").AddParser("number");
		RegisterShorthand("decorator", "value", ShorthandType::FallThrough);
	}

	SharedPtr<Decorator> InstanceDecorator(const String& /*name*/, const PropertyDictionary& /*properties*/,
		const DecoratorInstancerInterface& /*instancer_interface*/) override
	{
		return MakeShared<OpacityDecorator>(opacities);
	}

	Vector<float> opacities;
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

	// The alpha is the opacity of 255, rounded down.
	CheckAlpha(127);

	document->GetElementById("masked")->SetProperty("opacity", "0.2");
	CheckAlpha(51);
	CHECK(document->GetElementById("masked")->GetComputedValues().opacity() == 0.2f);

	document->Close();

	TestsShell::ShutdownShell();
}

static const String document_opacity_decorator_rml = R"(
<rml>
<head>
	<style>
		body { width: 800px; height: 600px; }
		div { display: block; width: 100px; height: 100px; opacity: 0.5; decorator: opacity-test(0); mask-image: opacity-test(0); }
	</style>
</head>

<body>
<div/>
</body>
</rml>
)";

TEST_CASE("mask_image.opacity_of_decorators")
{
	// The same decorator sees the opacity of its element when it decorates it, and none when it masks it.
	MaskImageRenderInterface render_interface;

	Context* context = TestsShell::GetContext(true, &render_interface);
	REQUIRE(context);

	OpacityDecoratorInstancer instancer;
	Factory::RegisterDecoratorInstancer("opacity-test", &instancer);

	ElementDocument* document = context->LoadDocumentFromMemory(document_opacity_decorator_rml);
	REQUIRE(document);
	document->Show();

	context->Update();
	context->Render();

	// Generating the data of both, then rendering both.
	const Vector<float> expected_opacities = {0.5f, 1.f, 0.5f, 1.f};
	CHECK(instancer.opacities == expected_opacities);

	document->Close();

	TestsShell::ShutdownShell();
}
