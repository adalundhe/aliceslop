#pragma once
#include "Game/Combat/Exchange.hpp"

namespace orra::impact {
// Borrowed only while the producer reacts to this crossing. A passive
// contact can have both sides. Only a paid return cancels the delivery.
struct SourceReceipt {
	const Hit* delivery = nullptr;
	const Event* reciprocal = nullptr;
	explicit operator bool() const { return delivery || reciprocal; }
	bool turned() const { return reciprocal && reciprocal->turned(); }
	Transfer reaction() const {
		if ( reciprocal )
			return reciprocal->response.transfer;
		if ( !delivery )
			throw std::logic_error( "Reaction without a committed contact" );
		// Nell will receive this side on her local step. Read the same
		// solution with opposite world impulse. No second damage write.
		auto transfer = evaluate( *delivery, anatomy::tissue( delivery->site.part ) ).transfer;
		transfer.impulseNs = -transfer.impulseNs;
		return transfer;
	}
};

[[nodiscard]] inline SourceReceipt commitSource( Exchange& exchange, const Receiver& recipient, uint32_t actor,
												 Shape feature, const Crossing& at, const Location& site,
												 const Part& material, const simd_float3x3& toBind ) {
	const auto replies = exchange.returns().size();
	const auto arrivals = exchange.delivered().count;
	// Offer this contact. Exchange owns eligibility and single consumption.
	// A prior deflection can share this emitter, channel and receiving site.
	if ( at.emitter != actor || !exchange.commit( recipient, feature, at, site, material, true, &toBind ) )
		return {};
	SourceReceipt result;
	if ( exchange.delivered().count > arrivals )
		result.delivery = &exchange.delivered().lastContact();
	if ( exchange.returns().size() > replies )
		result.reciprocal = &exchange.returns().begin()[replies];
	if ( result.turned() == bool( result.delivery ) )
		throw std::logic_error( "Inconsistent source receipt" );
	return result;
}
} // namespace orra::impact
