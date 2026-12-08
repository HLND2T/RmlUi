#include "../Common/TestsShell.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/EventListener.h>
#include <doctest.h>

using namespace Rml;

static const char* document_handle_rml = R"(
<rml>
<head>
	<title>Handle Test</title>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
body {
	left: 0;
	top: 0;
	width: 500px;
	height: 500px;
	background-color: #ccc;
}
#handle {
	position: absolute;
	top: -10px;
	left: -10px;
	width: 20px;
	height: 20px;
	background-color: #000
}
#target {
	position: absolute;
	background: #a33;
}
	</style>
</head>

<body>
	<handle id="handle"></handle>
	<div id="target"></div>
</body>
</rml>
)";

TEST_CASE("ElementHandle")
{
	Context* context = TestsShell::GetContext();
	ElementDocument* document = context->LoadDocumentFromMemory(document_handle_rml, "assets/");
	document->Show();

	Element* target = document->GetElementById("target");
	Element* handle = document->GetElementById("handle");
	REQUIRE(target);
	REQUIRE(handle);

	auto dispatch_mouse_event = [](EventId id, Element* dispatch_target, Vector2f mouse_pos) {
		Dictionary drag_start_parameters;
		drag_start_parameters["mouse_x"] = mouse_pos.x;
		drag_start_parameters["mouse_y"] = mouse_pos.y;
		dispatch_target->DispatchEvent(id, drag_start_parameters);
	};

	auto document_set_size = [&](Vector2f new_size) {
		document->SetProperty(PropertyId::Width, Property{new_size.x, Unit::PX});
		document->SetProperty(PropertyId::Height, Property{new_size.y, Unit::PX});
		context->Update();
	};

	SUBCASE("MoveTargetWithTopLeft")
	{
		handle->SetAttribute("move_target", "target");

		target->SetProperty(PropertyId::Top, Property(0, Unit::PX));
		target->SetProperty(PropertyId::Left, Property(0, Unit::PX));
		target->SetProperty(PropertyId::Width, Property(100, Unit::PX));
		target->SetProperty(PropertyId::Height, Property(100, Unit::PX));

		dispatch_mouse_event(EventId::Dragstart, handle, {0, 0});
		dispatch_mouse_event(EventId::Drag, handle, {10, 10});

		CHECK(target->GetProperty(PropertyId::Top)->Get<float>() == 10);
		CHECK(target->GetProperty(PropertyId::Left)->Get<float>() == 10);

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(10, 10));
		CHECK(target->GetBox().GetSize() == Vector2f(100, 100));

		document_set_size({1000, 1000});
		CHECK(target->GetAbsoluteOffset() == Vector2f(10, 10));
		CHECK(target->GetBox().GetSize() == Vector2f(100, 100));
	}

	SUBCASE("MoveTargetWithTopLeftRightBottom")
	{
		handle->SetAttribute("move_target", "target");

		target->SetProperty(PropertyId::Top, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Left, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Right, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Bottom, Property(50, Unit::PX));

		context->Update();
		REQUIRE(target->GetAbsoluteOffset() == Vector2f(50, 50));
		REQUIRE(target->GetBox().GetSize() == Vector2f(400, 400));

		dispatch_mouse_event(EventId::Dragstart, handle, {0, 0});
		dispatch_mouse_event(EventId::Drag, handle, {10, 10});

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(60, 60));
		CHECK(target->GetBox().GetSize() == Vector2f(400, 400));

		document_set_size({1000, 1000});
		CHECK(target->GetAbsoluteOffset() == Vector2f(60, 60));
		CHECK(target->GetBox().GetSize() == Vector2f(900, 900));
	}

	SUBCASE("MoveTargetWithWidthHeightBottomRight")
	{
		handle->SetAttribute("move_target", "target");

		target->SetProperty(PropertyId::Width, Property(100, Unit::PX));
		target->SetProperty(PropertyId::Height, Property(100, Unit::PX));
		target->SetProperty(PropertyId::Bottom, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Right, Property(50, Unit::PX));

		context->Update();
		REQUIRE(target->GetBox().GetSize() == Vector2f(100, 100));

		dispatch_mouse_event(EventId::Dragstart, handle, {0, 0});
		dispatch_mouse_event(EventId::Drag, handle, {10, 10});

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(360, 360));
		CHECK(target->GetBox().GetSize() == Vector2f(100, 100));

		document_set_size({1000, 1000});
		CHECK(target->GetAbsoluteOffset() == Vector2f(860, 860));
		CHECK(target->GetBox().GetSize() == Vector2f(100, 100));
	}

	SUBCASE("MoveTargetWithTopLeftRightBottomAndWidthHeight")
	{
		handle->SetAttribute("move_target", "target");

		target->SetProperty(PropertyId::Top, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Left, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Right, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Bottom, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Width, Property(100, Unit::PX));
		target->SetProperty(PropertyId::Height, Property(100, Unit::PX));

		context->Update();
		REQUIRE(target->GetAbsoluteOffset() == Vector2f(50, 50));
		REQUIRE(target->GetBox().GetSize() == Vector2f(100, 100));

		dispatch_mouse_event(EventId::Dragstart, handle, {0, 0});
		dispatch_mouse_event(EventId::Drag, handle, {10, 10});

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(60, 60));
		CHECK(target->GetBox().GetSize() == Vector2f(100, 100));

		document_set_size({1000, 1000});
		CHECK(target->GetAbsoluteOffset() == Vector2f(60, 60));
		CHECK(target->GetBox().GetSize() == Vector2f(100, 100));
	}

	SUBCASE("EdgeMarginDefaultConstrainsMoveTarget")
	{
		handle->SetAttribute("move_target", "target");

		target->SetProperty(PropertyId::Top, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Left, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Width, Property(100, Unit::PX));
		target->SetProperty(PropertyId::Height, Property(100, Unit::PX));

		context->Update();
		dispatch_mouse_event(EventId::Dragstart, handle, {0, 0});
		dispatch_mouse_event(EventId::Drag, handle, {-1000, -1000});

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(0, 0));
		CHECK(target->GetBox().GetSize() == Vector2f(100, 100));
	}

	SUBCASE("EdgeMarginLengthConstrainsMoveTarget")
	{
		handle->SetAttribute("move_target", "target");
		handle->SetAttribute("edge_margin", "10px 10px 10px 20px");

		target->SetProperty(PropertyId::Top, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Left, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Width, Property(100, Unit::PX));
		target->SetProperty(PropertyId::Height, Property(100, Unit::PX));

		context->Update();
		dispatch_mouse_event(EventId::Dragstart, handle, {0, 0});
		dispatch_mouse_event(EventId::Drag, handle, {-1000, -1000});

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(20, 10));
		CHECK(target->GetBox().GetSize() == Vector2f(100, 100));
	}

	SUBCASE("EdgeMarginPercentageConstrainsMoveTarget")
	{
		handle->SetAttribute("move_target", "target");
		handle->SetAttribute("edge_margin", "-50%");

		target->SetProperty(PropertyId::Top, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Left, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Width, Property(100, Unit::PX));
		target->SetProperty(PropertyId::Height, Property(100, Unit::PX));

		context->Update();
		dispatch_mouse_event(EventId::Dragstart, handle, {0, 0});
		dispatch_mouse_event(EventId::Drag, handle, {-1000, -1000});

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(-50, -50));
		CHECK(target->GetBox().GetSize() == Vector2f(100, 100));
	}

	SUBCASE("EdgeMarginNoneUnconstrainsMoveTarget")
	{
		handle->SetAttribute("move_target", "target");
		handle->SetAttribute("edge_margin", "none");

		target->SetProperty(PropertyId::Top, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Left, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Width, Property(100, Unit::PX));
		target->SetProperty(PropertyId::Height, Property(100, Unit::PX));

		context->Update();
		dispatch_mouse_event(EventId::Dragstart, handle, {0, 0});
		dispatch_mouse_event(EventId::Drag, handle, {-1000, -1000});

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(-950, -950));
		CHECK(target->GetBox().GetSize() == Vector2f(100, 100));
	}

	SUBCASE("EdgeMarginLengthConstrainsSizeTarget")
	{
		handle->SetAttribute("size_target", "target");
		handle->SetAttribute("edge_margin", "10px");

		target->SetProperty(PropertyId::Bottom, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Right, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Width, Property(100, Unit::PX));
		target->SetProperty(PropertyId::Height, Property(100, Unit::PX));

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(350, 350));
		CHECK(target->GetBox().GetSize() == Vector2f(100, 100));

		dispatch_mouse_event(EventId::Dragstart, handle, {0, 0});
		dispatch_mouse_event(EventId::Drag, handle, {500, 500});

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(350, 350));
		CHECK(target->GetBox().GetSize() == Vector2f(140, 140));
	}

	SUBCASE("EdgeMarginPercentageConstrainsSizeTarget")
	{
		handle->SetAttribute("size_target", "target");
		handle->SetAttribute("edge_margin", "-50%");

		target->SetProperty(PropertyId::Bottom, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Right, Property(50, Unit::PX));
		target->SetProperty(PropertyId::Width, Property(100, Unit::PX));
		target->SetProperty(PropertyId::Height, Property(100, Unit::PX));

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(350, 350));
		CHECK(target->GetBox().GetSize() == Vector2f(100, 100));

		dispatch_mouse_event(EventId::Dragstart, handle, {0, 0});
		dispatch_mouse_event(EventId::Drag, handle, {500, 500});

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(350, 350));
		CHECK(target->GetBox().GetSize() == Vector2f(200, 200));
	}

	SUBCASE("AutoMarginMove")
	{
		handle->SetAttribute("move_target", "target");

		target->SetProperty(PropertyId::Width, Property(100, Unit::PX));
		target->SetProperty(PropertyId::Height, Property(100, Unit::PX));
		target->SetProperty("margin", "auto");

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(200, 200));
		CHECK(target->GetBox().GetSize() == Vector2f(100, 100));

		dispatch_mouse_event(EventId::Dragstart, handle, {0, 0});
		dispatch_mouse_event(EventId::Drag, handle, {10, 10});

		CHECK(target->GetProperty(PropertyId::MarginTop)->Get<float>() == 200);
		CHECK(target->GetProperty(PropertyId::MarginRight)->Get<float>() == 200);
		CHECK(target->GetProperty(PropertyId::MarginBottom)->Get<float>() == 200);
		CHECK(target->GetProperty(PropertyId::MarginLeft)->Get<float>() == 200);
		CHECK(target->GetProperty(PropertyId::Top)->Get<float>() == 10);
		CHECK(target->GetProperty(PropertyId::Left)->Get<float>() == 10);

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(210, 210));
		CHECK(target->GetBox().GetSize() == Vector2f(100, 100));

		document_set_size({1000, 1000});
		CHECK(target->GetAbsoluteOffset() == Vector2f(210, 210));
		CHECK(target->GetBox().GetSize() == Vector2f(100, 100));
	}

	SUBCASE("AutoMarginMoveConstraints")
	{
		handle->SetAttribute("move_target", "target");

		target->SetProperty(PropertyId::Width, Property(100, Unit::PX));
		target->SetProperty(PropertyId::Height, Property(100, Unit::PX));
		target->SetProperty("margin", "auto");

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(200, 200));
		CHECK(target->GetBox().GetSize() == Vector2f(100, 100));

		dispatch_mouse_event(EventId::Dragstart, handle, {0, 0});
		dispatch_mouse_event(EventId::Drag, handle, {-1000, -1000});

		CHECK(target->GetProperty(PropertyId::Top)->Get<float>() == -200);
		CHECK(target->GetProperty(PropertyId::Left)->Get<float>() == -200);

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(0, 0));
		CHECK(target->GetBox().GetSize() == Vector2f(100, 100));
	}

	SUBCASE("AutoMarginSize")
	{
		handle->SetAttribute("size_target", "target");

		target->SetProperty(PropertyId::Width, Property(100, Unit::PX));
		target->SetProperty(PropertyId::Height, Property(100, Unit::PX));
		target->SetProperty("margin", "auto");

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(200, 200));
		CHECK(target->GetBox().GetSize() == Vector2f(100, 100));

		dispatch_mouse_event(EventId::Dragstart, handle, {0, 0});
		dispatch_mouse_event(EventId::Drag, handle, {10, 10});

		CHECK(target->GetProperty(PropertyId::MarginTop)->Get<float>() == 200);
		CHECK(target->GetProperty(PropertyId::MarginRight)->Get<float>() == 200);
		CHECK(target->GetProperty(PropertyId::MarginBottom)->Get<float>() == 200);
		CHECK(target->GetProperty(PropertyId::MarginLeft)->Get<float>() == 200);
		CHECK(target->GetProperty(PropertyId::Width)->Get<float>() == 110);
		CHECK(target->GetProperty(PropertyId::Height)->Get<float>() == 110);

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(200, 200));
		CHECK(target->GetBox().GetSize() == Vector2f(110, 110));
	}

	SUBCASE("AutoMarginSizeConstraints")
	{
		handle->SetAttribute("size_target", "target");

		target->SetProperty(PropertyId::Width, Property(100, Unit::PX));
		target->SetProperty(PropertyId::Height, Property(100, Unit::PX));
		target->SetProperty("margin", "auto");

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(200, 200));
		CHECK(target->GetBox().GetSize() == Vector2f(100, 100));

		dispatch_mouse_event(EventId::Dragstart, handle, {0, 0});
		dispatch_mouse_event(EventId::Drag, handle, {1000, 1000});

		context->Update();
		CHECK(target->GetAbsoluteOffset() == Vector2f(200, 200));
		CHECK(target->GetBox().GetSize() == Vector2f(300, 300));
	}

	TestsShell::RenderLoop();

	document->Close();
	TestsShell::ShutdownShell();
}

static const char* document_hidden_handle_rml = R"(
<rml>
<head>
	<title>Hidden Handle Test</title>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
body {
	left: 0;
	top: 0;
	width: 500px;
	height: 500px;
}
#target {
	position: absolute;
	left: 100px;
	top: 100px;
	width: 100px;
	height: 100px;
}
#handle {
	display: block;
	width: 100px;
	height: 20px;
}
	</style>
</head>

<body>
	<div id="target"><handle id="handle" move_target="target"/></div>
</body>
</rml>
)";

class CountListener : public EventListener {
public:
	void ProcessEvent(Event& /*event*/) override { num_events += 1; }

	int num_events = 0;
};

// Hides the document on each event, as a panel closing when its drag ends.
class HideListener : public CountListener {
public:
	explicit HideListener(ElementDocument* document) : document(document) {}

	void ProcessEvent(Event& event) override
	{
		CountListener::ProcessEvent(event);
		document->Hide();
	}

private:
	ElementDocument* document;
};

// A point on the handle of document_hidden_handle_rml, a move on it that starts the drag, and a point far from it where
// the button is released.
static constexpr int handle_x = 150;
static constexpr int handle_y = 110;
static constexpr int drag_move = 10;
static constexpr int release_x = 400;
static constexpr int release_y = 400;
static constexpr int left_button = 0;

TEST_CASE("ElementHandle.HiddenDocument")
{
	Context* context = TestsShell::GetContext();
	ElementDocument* document = context->LoadDocumentFromMemory(document_hidden_handle_rml, "assets/");
	document->Show();
	context->Update();

	Element* target = document->GetElementById("target");
	Element* handle = document->GetElementById("handle");
	REQUIRE(target);
	REQUIRE(handle);

	CountListener dragend;
	handle->AddEventListener(EventId::Dragend, &dragend);

	// Hiding the document ends the drag of its handle, with dragend if it had started: the moves and the release after
	// it leave the target where it was when the document hid, which is where it shows again.
	auto hide_move_release_show = [&](int num_dragend) {
		const Vector2f hidden_offset = target->GetAbsoluteOffset();

		document->Hide();
		CHECK(dragend.num_events == num_dragend);
		context->ProcessMouseMove(release_x, release_y, 0);
		context->ProcessMouseButtonUp(left_button, 0);
		CHECK(dragend.num_events == num_dragend);
		document->Show();
		context->Update();

		CHECK(target->GetAbsoluteOffset() == hidden_offset);
	};

	context->ProcessMouseMove(handle_x, handle_y, 0);
	context->ProcessMouseButtonDown(left_button, 0);

	SUBCASE("Started")
	{
		const Vector2f start_offset = target->GetAbsoluteOffset();

		context->ProcessMouseMove(handle_x + drag_move, handle_y + drag_move, 0);
		context->Update();
		REQUIRE(target->GetAbsoluteOffset() == start_offset + Vector2f(float(drag_move), float(drag_move)));

		hide_move_release_show(1);
	}

	SUBCASE("Pressed")
	{
		hide_move_release_show(0);
	}

	// The handle drags again once the document shows.
	const Vector2f shown_offset = target->GetAbsoluteOffset();
	const Vector2f shown_handle = handle->GetAbsoluteOffset() + Vector2f(float(drag_move), float(drag_move));

	context->ProcessMouseMove(int(shown_handle.x), int(shown_handle.y), 0);
	context->ProcessMouseButtonDown(left_button, 0);
	context->ProcessMouseMove(int(shown_handle.x) + drag_move, int(shown_handle.y) + drag_move, 0);
	context->ProcessMouseButtonUp(left_button, 0);
	context->Update();
	CHECK(target->GetAbsoluteOffset() == shown_offset + Vector2f(float(drag_move), float(drag_move)));

	handle->RemoveEventListener(EventId::Dragend, &dragend);
	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("ElementHandle.HiddenByDragend")
{
	Context* context = TestsShell::GetContext();
	ElementDocument* document = context->LoadDocumentFromMemory(document_hidden_handle_rml, "assets/");
	document->Show();
	context->Update();

	Element* handle = document->GetElementById("handle");
	REQUIRE(handle);

	// A dragend listener hiding the document ends the drag once, however the drag ends.
	HideListener dragend(document);
	handle->AddEventListener(EventId::Dragend, &dragend);

	context->ProcessMouseMove(handle_x, handle_y, 0);
	context->ProcessMouseButtonDown(left_button, 0);
	context->ProcessMouseMove(handle_x + drag_move, handle_y + drag_move, 0);

	SUBCASE("Release")
	{
		context->ProcessMouseButtonUp(left_button, 0);
		CHECK(dragend.num_events == 1);
	}

	SUBCASE("Hide")
	{
		document->Hide();
		CHECK(dragend.num_events == 1);
		context->ProcessMouseButtonUp(left_button, 0);
		CHECK(dragend.num_events == 1);
	}

	CHECK(!document->IsVisible());

	handle->RemoveEventListener(EventId::Dragend, &dragend);
	document->Close();
	TestsShell::ShutdownShell();
}
