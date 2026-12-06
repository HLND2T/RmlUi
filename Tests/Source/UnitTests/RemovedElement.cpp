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
		#container, #target, #source, #other {
			display: block;
			width: 100px;
			height: 100px;
		}
		#target {
			drag: drag;
			overflow: auto;
		}
		#source, #other {
			drag: drag-drop;
		}
	</style>
</head>
<body>
<div id="container"><div id="target"/></div>
<div id="source"/>
<div id="other"/>
<label id="label" for="target"/>
</body>
</rml>
)";

static const String basic_document_rml = R"(
<rml>
<head>
	<title>Test</title>
</head>
<body/>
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
<div id="kept" data-event-click="remove(); clicks = clicks + 1"/>
</body>
</rml>
)";

static const String load_document_rml = R"(<rml><head><title>Test</title></head><body onload="close"/></rml>)";

// Points inside #target and #source, and outside of all elements.
static constexpr int target_x = 50;
static constexpr int target_y = 50;
static constexpr int source_x = 50;
static constexpr int source_y = 150;
static constexpr int outside_x = 1000;
static constexpr int outside_y = 700;

// A move within an element, such as the one that starts a drag.
static constexpr int small_move = 1;

static constexpr int left_button = 0;
static constexpr int middle_button = 2;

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

static void UpdateAndRender(Context* context)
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
	UpdateAndRender(context);

	Element* container = document->GetElementById("container");
	Element* target = document->GetElementById("target");
	FunctionListener remove([container](Event&) { container->SetInnerRML(""); });

	SUBCASE("focus")
	{
		target->AddEventListener(EventId::Focus, &remove);
		CHECK_FALSE(target->Focus());
		CHECK(context->GetFocusElement() == document);
	}
	SUBCASE("blur")
	{
		Element* source = document->GetElementById("source");
		REQUIRE(source->Focus());
		source->AddEventListener(EventId::Blur, &remove);
		CHECK_FALSE(target->Focus());
		CHECK(context->GetFocusElement() == source);
	}
	SUBCASE("label")
	{
		target->AddEventListener(EventId::Focus, &remove);
		document->GetElementById("label")->Click();
	}

	CHECK(remove.num_events == 1);
	UpdateAndRender(context);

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
	UpdateAndRender(context);

	Element* container = document->GetElementById("container");
	Element* target = document->GetElementById("target");
	FunctionListener remove([container](Event&) { container->SetInnerRML(""); });

	SUBCASE("mouseover")
	{
		target->AddEventListener(EventId::Mouseover, &remove);
	}
	SUBCASE("mouseout")
	{
		context->ProcessMouseMove(source_x, source_y, 0);
		document->GetElementById("source")->AddEventListener(EventId::Mouseout, &remove);
	}

	context->ProcessMouseMove(target_x, target_y, 0);
	CHECK(remove.num_events == 1);
	CHECK(context->GetHoverElement() != target);
	UpdateAndRender(context);

	context->ProcessMouseMove(target_x + small_move, target_y, 0);
	CHECK(context->GetHoverElement() == container);
	UpdateAndRender(context);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("removed_element.nested_hover_update")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	REQUIRE(document);
	document->Show();
	ElementDocument* other_document = context->LoadDocumentFromMemory(basic_document_rml);
	REQUIRE(other_document);
	UpdateAndRender(context);

	// Closing a document updates the hover chain, nested in the update that sends 'mouseout'. The element entered by
	// the nested update is not entered again.
	Element* target = document->GetElementById("target");
	FunctionListener close([other_document](Event&) { other_document->Close(); });
	FunctionListener mouseover([](Event&) {});
	document->GetElementById("source")->AddEventListener(EventId::Mouseout, &close);
	target->AddEventListener(EventId::Mouseover, &mouseover);

	context->ProcessMouseMove(source_x, source_y, 0);
	context->ProcessMouseMove(target_x, target_y, 0);
	CHECK(close.num_events > 0);
	CHECK(mouseover.num_events == 1);
	UpdateAndRender(context);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("removed_element.mousedown")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	REQUIRE(document);
	document->Show();
	UpdateAndRender(context);

	// The pressed element, removed before it enters the active chain, is no longer the active element.
	Element* container = document->GetElementById("container");
	FunctionListener remove([container](Event&) { container->SetInnerRML(""); });
	document->GetElementById("target")->AddEventListener(EventId::Mousedown, &remove);

	context->ProcessMouseMove(target_x, target_y, 0);
	context->ProcessMouseButtonDown(left_button, 0);
	CHECK(remove.num_events == 1);

	document->Close();
	UpdateAndRender(context);
	context->ProcessMouseButtonUp(left_button, 0);

	TestsShell::ShutdownShell();
}

TEST_CASE("removed_element.hover_root")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	REQUIRE(document);
	document->Show();
	UpdateAndRender(context);

	// The root stays in the hover chain while the mouse moves over the document.
	FunctionListener mouseover([](Event&) {});
	context->GetRootElement()->AddEventListener(EventId::Mouseover, &mouseover, true);

	context->ProcessMouseMove(outside_x, outside_y, 0);
	const int num_events = mouseover.num_events;
	context->ProcessMouseMove(outside_x + small_move, outside_y, 0);
	CHECK(mouseover.num_events == num_events);
	CHECK(context->GetHoverElement() == document);

	context->GetRootElement()->RemoveEventListener(EventId::Mouseover, &mouseover, true);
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
	UpdateAndRender(context);

	Element* container = document->GetElementById("container");
	Element* target = document->GetElementById("target");
	FunctionListener remove([container](Event&) { container->SetInnerRML(""); });
	FunctionListener drag([](Event&) {});
	target->AddEventListener(EventId::Dragstart, &remove);
	container->AddEventListener(EventId::Drag, &drag);

	context->ProcessMouseMove(target_x, target_y, 0);
	context->ProcessMouseButtonDown(left_button, 0);
	context->ProcessMouseMove(target_x + small_move, target_y, 0);
	CHECK(remove.num_events == 1);
	CHECK(drag.num_events == 0);
	context->ProcessMouseButtonUp(left_button, 0);
	UpdateAndRender(context);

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
	UpdateAndRender(context);

	Element* container = document->GetElementById("container");
	Element* target = document->GetElementById("target");
	FunctionListener remove([container](Event&) { container->SetInnerRML(""); });
	FunctionListener drop([](Event&) {});
	target->AddEventListener(EventId::Dragover, &remove);
	container->AddEventListener(EventId::Dragdrop, &drop);

	context->ProcessMouseMove(source_x, source_y, 0);
	context->ProcessMouseButtonDown(left_button, 0);
	context->ProcessMouseMove(source_x + small_move, source_y, 0);
	context->ProcessMouseMove(target_x, target_y, 0);
	CHECK(remove.num_events == 1);
	context->ProcessMouseButtonUp(left_button, 0);
	CHECK(drop.num_events == 0);
	UpdateAndRender(context);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("removed_element.dragover_source")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	REQUIRE(document);
	document->Show();
	UpdateAndRender(context);

	// Removing the dragged element cancels the drag, and none of the elements it was over stay in its state.
	Element* container = document->GetElementById("container");
	Element* target = document->GetElementById("target");
	Element* source = document->GetElementById("source");
	FunctionListener remove([source](Event&) { source->GetParentNode()->RemoveChild(source); });
	target->AddEventListener(EventId::Dragover, &remove);

	context->ProcessMouseMove(source_x, source_y, 0);
	context->ProcessMouseButtonDown(left_button, 0);
	context->ProcessMouseMove(source_x + small_move, source_y, 0);
	context->ProcessMouseMove(target_x, target_y, 0);
	CHECK(remove.num_events == 1);
	context->ProcessMouseButtonUp(left_button, 0);

	container->SetInnerRML("");
	UpdateAndRender(context);

	// #other has moved up into the place of the removed #source.
	context->ProcessMouseMove(source_x, source_y, 0);
	REQUIRE(context->GetHoverElement() == document->GetElementById("other"));
	context->ProcessMouseButtonDown(left_button, 0);
	context->ProcessMouseMove(source_x + small_move, source_y, 0);
	context->ProcessMouseMove(target_x, target_y, 0);
	context->ProcessMouseButtonUp(left_button, 0);
	UpdateAndRender(context);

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
	UpdateAndRender(context);

	Element* container = document->GetElementById("container");
	Element* target = document->GetElementById("target");
	FunctionListener remove([container](Event&) { container->SetInnerRML(""); });
	target->AddEventListener(EventId::Mousescroll, &remove);

	context->ProcessMouseMove(target_x, target_y, 0);

	SUBCASE("wheel")
	{
		const float wheel_delta = 1.f;
		CHECK(context->ProcessMouseWheel(wheel_delta, 0));
	}
	SUBCASE("autoscroll")
	{
		context->ProcessMouseButtonDown(middle_button, 0);
		context->ProcessMouseButtonUp(middle_button, 0);
	}

	CHECK(remove.num_events == 1);
	UpdateAndRender(context);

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
	UpdateAndRender(context);

	Element* container = document->GetElementById("container");
	Element* target = document->GetElementById("target");
	const double duration = 0.1;
	const double after_end = 2 * duration;
	target->Animate("opacity", Property(0.f, Unit::NUMBER), duration);
	target->Animate("width", Property(0.f, Unit::PX), duration);

	// The listener outlives the target, which keeps it if the animations do not end.
	Element* removed_parent = nullptr;
	FunctionListener remove([&removed_parent](Event&) { removed_parent->SetInnerRML(""); });
	target->AddEventListener(EventId::Animationend, &remove);

	SUBCASE("target")
	{
		removed_parent = container;
	}
	SUBCASE("parent")
	{
		removed_parent = document;
	}

	system_interface->SetManualTime(after_end);
	UpdateAndRender(context);
	CHECK(remove.num_events == 1);

	UpdateAndRender(context);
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
	UpdateAndRender(context);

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
	UpdateAndRender(context);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("removed_element.select_open")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(select_document_rml);
	REQUIRE(document);
	document->Show();
	UpdateAndRender(context);

	// An open select box listens to its document's scrolling until the select element is destroyed.
	auto select = rmlui_dynamic_cast<ElementFormControlSelect*>(document->GetElementById("target"));
	REQUIRE(select);
	select->ShowSelectBox();
	UpdateAndRender(context);

	document->GetElementById("container")->SetInnerRML("");
	document->DispatchEvent(EventId::Scroll, Dictionary());
	UpdateAndRender(context);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("removed_element.data_event")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	int clicks = 0;
	String removed_id;
	ElementPtr kept_element;
	DataModelConstructor constructor = context->CreateDataModel("removed");
	REQUIRE(constructor);
	REQUIRE(constructor.Bind("clicks", &clicks));
	REQUIRE(constructor.BindEventCallback("remove", [&removed_id, &kept_element](DataModelHandle, Event& event, const VariantList&) {
		Element* element = event.GetCurrentElement();
		removed_id = element->GetId();
		if (removed_id == "target")
			element->GetParentNode()->SetInnerRML("");
		else if (removed_id == "kept")
			kept_element = element->GetParentNode()->RemoveChild(element);
		else
			element->SetInnerRML("");
	}));

	ElementDocument* document = context->LoadDocumentFromMemory(data_document_rml);
	REQUIRE(document);
	document->Show();
	UpdateAndRender(context);

	SUBCASE("element")
	{
		document->GetElementById("target")->Click();
		CHECK(removed_id == "target");
		CHECK(clicks == 0);
	}
	SUBCASE("target")
	{
		document->GetElementById("inner")->Click();
		CHECK(removed_id == "outer");
		CHECK(clicks == 0);
	}
	SUBCASE("kept")
	{
		// The element still exists, so its expression runs to the end, although its controller is gone.
		document->GetElementById("kept")->Click();
		CHECK(removed_id == "kept");
		CHECK(clicks == 1);
		kept_element.reset();
	}

	UpdateAndRender(context);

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
	UpdateAndRender(context);

	Function<void()> close_again;
	FunctionListener close([&close_again](Event&) { close_again(); });
	document->AddEventListener(EventId::Unload, &close);

	SUBCASE("close")
	{
		close_again = [document]() { document->Close(); };
	}
	SUBCASE("unload_all")
	{
		close_again = [context]() { context->UnloadAllDocuments(); };
	}

	document->Close();
	CHECK(close.num_events == 1);

	// The listener has closed the document already.
	UpdateAndRender(context);
	CHECK(context->GetNumDocuments() == 0);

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

	CHECK(context->LoadDocumentFromMemory(load_document_rml) == nullptr);
	CHECK(close.num_events == 1);
	UpdateAndRender(context);

	Factory::RegisterEventListenerInstancer(nullptr);
	TestsShell::ShutdownShell();
}
