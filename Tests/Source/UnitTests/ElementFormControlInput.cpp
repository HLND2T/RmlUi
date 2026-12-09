#include "../Common/TestsShell.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <doctest.h>
#include <initializer_list>

using namespace Rml;

TEST_CASE("form.input.text.no_font")
{
	// Missing font style causes intrinsic width of 'input.text' to be set to zero pixels. Ensure we handle this gracefully without assertions.
	const String document_rml = R"(<rml>
	<head>
		<link type="text/rcss" href="/assets/rml.rcss" />
		<style>
			body {
				color: white;
				width: 300dp;
				height: 225dp;
			}
			input.text {
				border: 1px #000000;
				padding: 5dp 36dp 5dp 12dp;
				background: #fff;
				border-radius: 8dp;
			}
		</style>
	</head>

	<body>
		<input type="text"/>
	</body>
</rml>)";

	Context* context = TestsShell::GetContext();

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	document->Show();
	context->Update();
	context->Render();

	document->Close();
	TestsShell::ShutdownShell();
}

static Element* FindSliderChild(Element* parent, const String& tag)
{
	// The slider's elements are non-DOM children, after the DOM ones.
	for (int child_index = 0; child_index < parent->GetNumChildren(true); child_index++)
	{
		Element* child = parent->GetChild(child_index);
		if (child->GetTagName() == tag)
			return child;
	}

	return nullptr;
}

TEST_CASE("form.input.range.disabled")
{
	// The slider's elements are disabled with the input, and enabled again with it (HLND2T/HLND2T-DiligentGraphics#2285).
	const String document_rml = R"(<rml>
	<head>
		<link type="text/rcss" href="/assets/rml.rcss" />
	</head>

	<body>
		<input type="range" id="slider" min="0" max="100" value="50" disabled/>
	</body>
</rml>)";

	Context* context = TestsShell::GetContext();

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	document->Show();
	context->Update();
	context->Render();

	Element* slider = document->GetElementById("slider");
	REQUIRE(slider);

	Element* track = FindSliderChild(slider, "slidertrack");
	REQUIRE(track);

	Element* progress = FindSliderChild(track, "sliderprogress");
	Element* bar = FindSliderChild(slider, "sliderbar");
	Element* arrow_dec = FindSliderChild(slider, "sliderarrowdec");
	Element* arrow_inc = FindSliderChild(slider, "sliderarrowinc");
	REQUIRE(progress);
	REQUIRE(bar);
	REQUIRE(arrow_dec);
	REQUIRE(arrow_inc);

	const auto AreElementsDisabled = [&](bool disabled) {
		for (Element* element : {track, progress, bar, arrow_dec, arrow_inc})
		{
			if (element->IsPseudoClassSet("disabled") != disabled)
				return false;
		}
		return true;
	};

	CHECK(AreElementsDisabled(true));

	// Enabled again: cleared as the attribute changes, and after the next update.
	slider->RemoveAttribute("disabled");
	CHECK(AreElementsDisabled(false));
	context->Update();
	context->Render();
	CHECK(AreElementsDisabled(false));

	// Disabled again: set as the attribute changes, not only when the slider is next formatted.
	slider->SetAttribute("disabled", "");
	CHECK(AreElementsDisabled(true));
	context->Update();
	context->Render();
	CHECK(AreElementsDisabled(true));

	document->Close();
	TestsShell::ShutdownShell();
}
