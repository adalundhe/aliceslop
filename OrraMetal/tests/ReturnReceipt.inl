// Use the same event that grants credit in play. A sound byte alone
// deliberately carries no authority. The inputs are synthetic game units.
inline void confirmReturn( orra::Perception& cue, uint32_t caller, uint64_t serial ) {
	using namespace orra::impact;
	Injuries state;
	Events events;
	Hit h{};
	h.serial = serial;
	h.source = nell;
	h.recipient = caller;
	h.shape = { Object::Guard, Action::Deflect, 2, { 3, 3 } };
	h.contact = { { 0, 0, 114 }, { 1, 0, 0 }, { 5, 0, 0 }, {}, .5f };
	h.site = { {}, { -1, 0, 0 }, 0 };
	const auto* e = events.apply( state, h, { Medium::Iron, 10 } );
	if ( !e )
		throw std::logic_error( "Missing synthetic return" );
	cue.confirm( *e );
	if ( !cue.reply.returnedBy( caller ) )
		throw std::logic_error( "Unconfirmed synthetic return" );
}
