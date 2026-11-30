#pragma once

// -----------------------------------------------------------------------------
// PanelInput: what the knob board (HW-787AB) did since the last control
// frame: knob detents and button press edges, plus which buttons are held.
// Comes from the I2C thread on the Pi, or from the desktop GUI's preview.
// -----------------------------------------------------------------------------

namespace gm {

struct PanelInput {
	int turns = 0;            ///< detents, + = clockwise
	bool push = false;        ///< the knob was pressed (edge)
	bool confirm = false;     ///< CONFIRM was pressed (edge)
	bool back = false;        ///< BACK was pressed (edge)
	bool pushDown = false;    ///< the knob is held now
	bool confirmDown = false;
	bool backDown = false;

	bool any() const { return turns != 0 || push || confirm || back || pushDown || confirmDown || backDown; }

	/// Add a later reading to this one: turns add up, edges are kept, held
	/// levels are the later ones.
	void merge(const PanelInput & later) {
		turns += later.turns;
		push = push || later.push;
		confirm = confirm || later.confirm;
		back = back || later.back;
		pushDown = later.pushDown;
		confirmDown = later.confirmDown;
		backDown = later.backDown;
	}
};

} // namespace gm
