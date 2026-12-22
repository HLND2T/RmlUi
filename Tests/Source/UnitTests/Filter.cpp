#include "../Common/TestsInterface.h"
#include "../Common/TestsShell.h"
#include <RmlUi/Core/CompiledFilterShader.h>
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/Filter.h>
#include <RmlUi/Core/PropertyDefinition.h>
#include <RmlUi/Core/PropertyDictionary.h>
#include <RmlUi/Core/RenderManager.h>
#include <algorithm>
#include <doctest.h>

using namespace Rml;
class FilterTest;

struct CompiledTestFilter {
	String element_id;
	const FilterTest* filter;
};
static Vector<CompiledTestFilter> compiled_test_filters;

class FilterTest : public Filter {
public:
	FilterTest(float value, Unit unit) : value(value), unit(unit) {}

	CompiledFilter CompileFilter(Element* element) const override
	{
		compiled_test_filters.push_back({element->GetId(), this});
		return element->GetRenderManager()->CompileFilter("FilterTest", {});
	}

	float value = 0.f;
	Unit unit = Unit::UNKNOWN;
};

class FilterTestInstancer : public FilterInstancer {
public:
	enum class ValueType { NumberPercent, Angle };

	FilterTestInstancer()
	{
		id = RegisterProperty("value", "10cm").AddParser("length").GetId();
		RegisterShorthand("filter", "value", ShorthandType::FallThrough);
	}

	SharedPtr<Filter> InstanceFilter(const String& /*name*/, const PropertyDictionary& properties) override
	{
		const Property* p_value = properties.GetProperty(id);
		if (!p_value)
			return nullptr;

		CHECK(Any(p_value->unit & Unit::LENGTH));
		num_instances += 1;

		return MakeShared<FilterTest>(p_value->Get<float>(), p_value->unit);
	}

	int num_instances = 0;

private:
	PropertyId id = {};
};

static const String document_filter_rml = R"(
<rml>
<head>
	<style>
		body {
			top: 100px;
			left: 200px;
			width: 800px;
			height: 600px;
		}
		div {
			display: block;
			width: 400px;
			height: 300px;
		}
		#a    { filter: test(); }
		#b    { filter: test(0); }
		#c,#d { filter: test(1dp); }
	</style>
</head>

<body>
	<div id="a"/>
	<div id="b"/>
	<div id="c"/>
	<div id="d"/>
</body>
</rml>
)";

TEST_CASE("filter")
{
	compiled_test_filters.clear();
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	FilterTestInstancer instancer;
	Rml::Factory::RegisterFilterInstancer("test", &instancer);

	ElementDocument* document = context->LoadDocumentFromMemory(document_filter_rml);
	document->Show();

	TestsShell::RenderLoop();

	struct ExpectedCompiledFilter {
		float value;
		Unit unit;
	};

	// Map element ID to its expected filter value and unit.
	UnorderedMap<String, ExpectedCompiledFilter> expected_compiled_filters = {
		{"a", {10.f, Unit::CM}},
		{"b", {0.f, Unit::PX}},
		{"c", {1.f, Unit::DP}},
		{"d", {1.f, Unit::DP}},
	};
	for (const auto& compiled_filter : compiled_test_filters)
	{
		INFO("ID #", compiled_filter.element_id);
		auto it = expected_compiled_filters.find(compiled_filter.element_id);

		const bool id_found = (it != expected_compiled_filters.end());
		CHECK(id_found);
		if (!id_found)
			continue;

		const ExpectedCompiledFilter& expected = it->second;
		CHECK(compiled_filter.filter->value == expected.value);
		CHECK(compiled_filter.filter->unit == expected.unit);
	}

	// Check that filters are not compiled more than once for each element.
	CHECK(compiled_test_filters.size() == expected_compiled_filters.size());

	// Filters aren't cached like decorators are, so each element will instance a new decorator even if they refer to
	// the same style rule. Thus, here producing 4 instead of 3 unique instances.
	CHECK(instancer.num_instances == expected_compiled_filters.size());

	auto& counters = TestsShell::GetTestsRenderInterface()->GetCounters();
	CHECK(counters.compile_filter == expected_compiled_filters.size());
	CHECK(counters.release_filter == 0);

	document->Close();
	context->Update();

	CHECK(counters.compile_filter == expected_compiled_filters.size());
	CHECK(counters.release_filter == expected_compiled_filters.size());

	TestsShell::ShutdownShell();
}

// Records whether the clip mask is enabled during each composite.
class ClipMaskRenderInterface : public TestsRenderInterface {
public:
	void EnableClipMask(bool enable) override { clip_mask_enabled = enable; }

	LayerHandle PushLayer() override { return ++num_layers; }
	void PopLayer() override { --num_layers; }

	void CompositeLayers(LayerHandle source, LayerHandle destination, BlendMode /*blend_mode*/, Span<const CompiledFilterHandle> /*filters*/) override
	{
		composites.push_back({source, destination, clip_mask_enabled});
	}

	struct Composite {
		LayerHandle source;
		LayerHandle destination;
		bool clip_mask_enabled;
	};
	Vector<Composite> composites;

private:
	LayerHandle num_layers = 0;
	bool clip_mask_enabled = false;
};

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

TEST_CASE("filter.backdrop_clip_mask")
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
