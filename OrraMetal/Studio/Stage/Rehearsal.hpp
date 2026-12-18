#pragma once

// The rehearsal: what a person feeds a stage to see how it answers. In the game these come from play: a
// blast, a voice, a blow landing. Here each is drawn on the shot's own time, and the engine's systems are
// given it as they would be given the real thing.

#include "Show.hpp"
#include "Stage.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace orra::stage {

struct TryKey {
	double seconds = 0.;
	float value = 0.f;
};

// One of the engine's measured inputs, over the shot.
struct TrySignal {
	// Eases from key to key; otherwise holds each value until the next.
	bool smooth = true;
};

// Something that happens at one moment.
struct TryEvent {
	double seconds = 0.;
	automation::TriggerEventKind kind = automation::TriggerEventKind::OnNamedEvent;
	float amount = 1.f;
};

class Rehearsal final : public System {
public:
	static void describe( std::vector<Kind>& kinds ) {
		std::vector<std::string> inputs;
		for ( const auto& [name, usual] : Show::inputs() )
			inputs.push_back( name );
		kinds.push_back( Kind::of<TrySignal>( "try", "signal" )
							 .choose( "input", inputs )
							 .list( "keys", Kind::of<TryKey>( "try", "key" ).time( "seconds" ).rules, 4096 )
							 .curve( "keys", "seconds", "value" )
							 .looks( "signal", "quiet" )
							 .first( { "input", "keys", "smooth" } ) );
		kinds.push_back( Kind::of<TryEvent>( "try", "event" )
							 .time( "seconds" )
							 .link( "name", { "*" } )
							 .looks( "moment", "quiet" )
							 .first( { "seconds", "kind", "name", "amount" } ) );
	}

	void build( Setting& setting, Recorder& record ) override {
		record.says( "try", "fed in", "reach" );
		for ( const Item& item : setting.document.items ) {
			if ( item.kind == "try.signal" ) {
				const auto made = stage::made<TrySignal>( item, setting.faults, {}, { "input", "keys" } );
				const auto keys = listed<TryKey>( item, "keys", setting.faults );
				if ( !made || !keys )
					continue;
				Signal signal;
				signal.id = item.id;
				signal.input = std::string( item.values.at( "input" ).string() );
				signal.smooth = made->smooth;
				signal.keys = *keys;
				std::stable_sort( signal.keys.begin(), signal.keys.end(),
								  []( const TryKey& a, const TryKey& b ) { return a.seconds < b.seconds; } );
				if ( signal.input.empty() )
					setting.faults.push_back( { item.id, "input", "feeds nothing yet" } );
				else
					signals_.push_back( std::move( signal ) );
			} else if ( item.kind == "try.event" ) {
				const auto event = made<TryEvent>( item, setting.faults, {}, { "name" } );
				if ( !event )
					continue;
				Moment moment;
				moment.id = item.id;
				moment.event = *event;
				moment.name = std::string( item.values.at( "name" ).string() );
				moments_.push_back( std::move( moment ) );
			}
		}
	}

	void step( Frame& frame, Recorder& record ) override {
		for ( const Signal& signal : signals_ ) {
			if ( signal.keys.empty() )
				continue;
			double value = signal.keys.front().value;
			for ( size_t i = 0; i < signal.keys.size(); ++i ) {
				const TryKey& key = signal.keys[i];
				if ( frame.seconds < key.seconds )
					break;
				value = key.value;
				if ( signal.smooth && i + 1 < signal.keys.size() ) {
					const TryKey& next = signal.keys[i + 1];
					const double span = next.seconds - key.seconds;
					if ( span > 1.e-9 && frame.seconds < next.seconds )
						value = key.value + ( next.value - key.value ) * ( frame.seconds - key.seconds ) / span;
				}
			}
			frame.signals[signal.input] = value;
			record.value( signal.id, "value", value );
		}
		const describe::Choices& kinds = describe::choices<automation::TriggerEventKind>();
		for ( Moment& moment : moments_ ) {
			if ( moment.done || frame.seconds + 1.e-9 < moment.event.seconds )
				continue;
			moment.done = true;
			frame.heard.push_back( { std::string( kinds.name( int64_t( moment.event.kind ) ) ),
									 moment.name.empty() ? moment.id : moment.name, moment.event.amount, "try" } );
			record.event( "try", moment.id );
		}
	}

private:
	struct Signal {
		std::string id, input;
		bool smooth = true;
		std::vector<TryKey> keys;
	};
	struct Moment {
		std::string id, name;
		TryEvent event;
		bool done = false;
	};
	std::vector<Signal> signals_;
	std::vector<Moment> moments_;
};

} // namespace orra::stage
