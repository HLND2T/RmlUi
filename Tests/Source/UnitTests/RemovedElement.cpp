#include "../Common/TestsInterface.h"
#include "../Common/TestsShell.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Elements/ElementFormControlSelect.h>
#include <RmlUi/Core/EventListener.h>
#include <RmlUi/Core/EventListenerInstancer.h>
#include <RmlUi/Core/Factory.h>
#include <doctest.h>

using namespace Rml;

// Event listeners and callbacks below remove the element they are called for, after which the library must no longer
// use it.

static const String document_rml = R"(
<rml>
<head>
	<title>Test</title>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body {
			left: 0;
			top: 0;
			right: 0;
			bottom: 0;
		}
		#container, #target, #source {
			display: block;
			width: 100px;
			height: 100px;
		}
		#target {
			drag: drag;
			overflow: auto;
		}
		#source {
			drag: drag-drop;
		}
	</style>
</head>
<body>
<div id="container"><div id="target"/></div>
<div id="source"/>
</body>
</rml>
)";

static const String select_document_rml = R"(
<rml>
<head>
	<title>Test</title>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body {
			font-family: LatoLatin;
		}
	</style>
</head>
<body>
<div id="container">
	<select id="target">
		<option value="a" selected>A</option>
		<option value="b">B</option>
	</select>
</div>
</body>
</rml>
)";

static const String data_document_rml = R"(
<rml>
<head>
	<title>Test</title>
	<link type="text/rcss" href="/assets/rml.rcss"/>
</head>
<body data-model="removed">
<div id="container"><div id="target" data-event-click="remove(); clicks = clicks + 1"/></div>
<div id="outer" data-event-click="remove(); clicks = clicks + 1"><div id="inner"/></div>
</body>
</rml>
)";

// The points inside #target, and #container's below it, and inside #source.
static constexpr int target_x = 50;
static constexpr int target_y = 50;
static constexpr int source_x = 50;
static constexpr int source_y = 150;

class FunctionListener : public EventListener {
public:
	explicit FunctionListener(Function<void(Event&)> function) : function(std::move(function)) {}

	void ProcessEvent(Event& event) override
	{
		num_events += 1;
		function(event);
	}

	int num_events = 0;

private:
	Function<void(Event&)> function;
};

static void Advance(Context* context)
{
	context->Update();
	context->Render();
}

TEST_CASE("removed_element.focus")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	REQUIRE(document);
	document->Show();
	Advance(context);

	Element* container = document->GetElementById("container");
	Element* target = document->GetElementById("target");
	FunctionListener remove([container](Event&) { container->SetInnerRML(""); });
	target->AddEventListener(EventId::Focus, &remove);

	CHECK_FALSE(target->Focus());
	CHECK(remove.num_events == 1);
	CHECK(context->GetFocusElement() == document);
	Advance(context);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("removed_element.mouseover")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	REQUIRE(document);
	document->Show();
	Advance(context);

	Element* container = document->GetElementById("container");
	Element* target = document->GetElementById("target");
	FunctionListener remove([container](Event&) { container->SetInnerRML(""); });
	target->AddEventListener(EventId::Mouseover, &remove);

	context->ProcessMouseMove(target_x, target_y, 0);
	CHECK(remove.num_events == 1);
	CHECK(context->GetHoverElement() != target);
	Advance(context);

	context->ProcessMouseMove(target_x + 1, target_y, 0);
	CHECK(context->GetHoverElement() == container);
	Advance(context);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("removed_element.dragstart")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	REQUIRE(document);
	document->Show();
	Advance(context);

	Element* container = document->GetElementById("container");
	Element* target = document->GetElementById("target");
	FunctionListener remove([container](Event&) { container->SetInnerRML(""); });
	FunctionListener drag([](Event&) {});
	target->AddEventListener(EventId::Dragstart, &remove);
	container->AddEventListener(EventId::Drag, &drag);

	context->ProcessMouseMove(target_x, target_y, 0);
	context->ProcessMouseButtonDown(0, 0);
	context->ProcessMouseMove(target_x + 1, target_y, 0);
	CHECK(remove.num_events == 1);
	CHECK(drag.num_events == 0);
	context->ProcessMouseButtonUp(0, 0);
	Advance(context);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("removed_element.dragover")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	REQUIRE(document);
	document->Show();
	Advance(context);

	Element* container = document->GetElementById("container");
	Element* target = document->GetElementById("target");
	FunctionListener remove([container](Event&) { container->SetInnerRML(""); });
	FunctionListener drop([](Event&) {});
	target->AddEventListener(EventId::Dragover, &remove);
	container->AddEventListener(EventId::Dragdrop, &drop);

	context->ProcessMouseMove(source_x, source_y, 0);
	context->ProcessMouseButtonDown(0, 0);
	context->ProcessMouseMove(source_x + 1, source_y, 0);
	context->ProcessMouseMove(target_x, target_y, 0);
	CHECK(remove.num_events == 1);
	context->ProcessMouseButtonUp(0, 0);
	CHECK(drop.num_events == 0);
	Advance(context);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("removed_element.mousescroll")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	REQUIRE(document);
	document->Show();
	Advance(context);

	Element* container = document->GetElementById("container");
	Element* target = document->GetElementById("target");
	FunctionListener remove([container](Event&) { container->SetInnerRML(""); });
	target->AddEventListener(EventId::Mousescroll, &remove);

	context->ProcessMouseMove(target_x, target_y, 0);

	SUBCASE("wheel")
	{
		CHECK(context->ProcessMouseWheel(1.f, 0));
	}
	SUBCASE("autoscroll")
	{
		context->ProcessMouseButtonDown(2, 0);
		context->ProcessMouseButtonUp(2, 0);
	}

	CHECK(remove.num_events == 1);
	Advance(context);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("removed_element.animationend")
{
	TestsSystemInterface* system_interface = TestsShell::GetTestsSystemInterface();
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	system_interface->SetManualTime(0.0);

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	REQUIRE(document);
	document->Show();
	Advance(context);

	Element* container = document->GetElementById("container");
	Element* target = document->GetElementById("target");
	const double duration = 0.1;
	target->Animate("opacity", Property(0.f, Unit::NUMBER), duration);
	target->Animate("width", Property(0.f, Unit::PX), duration);

	SUBCASE("target")
	{
		FunctionListener remove([container](Event&) { container->SetInnerRML(""); });
		target->AddEventListener(EventId::Animationend, &remove);

		system_interface->SetManualTime(2 * duration);
		Advance(context);
		CHECK(remove.num_events == 1);
	}
	SUBCASE("parent")
	{
		Element* body = document;
		FunctionListener remove([body](Event&) { body->SetInnerRML(""); });
		target->AddEventListener(EventId::Animationend, &remove);

		system_interface->SetManualTime(2 * duration);
		Advance(context);
		CHECK(remove.num_events == 1);
	}

	Advance(context);
	system_interface->SetManualTime(0.0);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("removed_element.select_change")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(select_document_rml);
	REQUIRE(document);
	document->Show();
	Advance(context);

	Element* container = document->GetElementById("container");
	auto select = rmlui_dynamic_cast<ElementFormControlSelect*>(document->GetElementById("target"));
	REQUIRE(select);
	FunctionListener remove([container](Event&) { container->SetInnerRML(""); });
	select->AddEventListener(EventId::Change, &remove);

	SUBCASE("value")
	{
		select->SetValue("b");
	}
	SUBCASE("selection")
	{
		select->SetSelection(1);
	}

	CHECK(remove.num_events == 1);
	CHECK(document->GetElementById("target") == nullptr);
	Advance(context);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("removed_element.data_event")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	int clicks = 0;
	String removed_id;
	DataModelConstructor constructor = context->CreateDataModel("removed");
	REQUIRE(constructor);
	REQUIRE(constructor.Bind("clicks", &clicks));
	REQUIRE(constructor.BindEventCallback("remove", [&removed_id](DataModelHandle, Event& event, const VariantList&) {
		Element* element = event.GetCurrentElement();
		removed_id = element->GetId();
		if (removed_id == "target")
			element->GetParentNode()->SetInnerRML("");
		else
			element->SetInnerRML("");
	}));

	ElementDocument* document = context->LoadDocumentFromMemory(data_document_rml);
	REQUIRE(document);
	document->Show();
	Advance(context);

	SUBCASE("element")
	{
		document->GetElementById("target")->Click();
		CHECK(removed_id == "target");
	}
	SUBCASE("target")
	{
		document->GetElementById("inner")->Click();
		CHECK(removed_id == "outer");
	}

	CHECK(clicks == 0);
	Advance(context);

	document->Close();
	context->RemoveDataModel("removed");
	TestsShell::ShutdownShell();
}

TEST_CASE("removed_element.unload")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	REQUIRE(document);
	document->Show();
	Advance(context);

	FunctionListener close([document](Event&) { document->Close(); });
	document->AddEventListener(EventId::Unload, &close);

	document->Close();
	CHECK(close.num_events == 1);
	Advance(context);

	TestsShell::ShutdownShell();
}

TEST_CASE("removed_element.load")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	// Closes the document on its 'load' event and updates the context, which releases the document.
	class CloseListener : public EventListener {
	public:
		explicit CloseListener(Context* context) : context(context) {}

		void ProcessEvent(Event& event) override
		{
			num_events += 1;
			rmlui_static_cast<ElementDocument*>(event.GetCurrentElement())->Close();
			context->Update();
		}

		Context* context;
		int num_events = 0;
	};

	class CloseListenerInstancer : public EventListenerInstancer {
	public:
		explicit CloseListenerInstancer(CloseListener* listener) : listener(listener) {}

		EventListener* InstanceEventListener(const String& /*value*/, Element* /*element*/) override { return listener; }

	private:
		CloseListener* listener;
	};

	CloseListener close(context);
	CloseListenerInstancer instancer(&close);
	Factory::RegisterEventListenerInstancer(&instancer);

	CHECK(context->LoadDocumentFromMemory(R"(<rml><head><title>Test</title></head><body onload="close"/></rml>)") == nullptr);
	CHECK(close.num_events == 1);
	Advance(context);

	Factory::RegisterEventListenerInstancer(nullptr);
	TestsShell::ShutdownShell();
}
