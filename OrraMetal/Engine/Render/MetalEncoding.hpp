#pragma once
#if defined( __APPLE__ ) && defined( __OBJC__ )
#import <Metal/Metal.h>
#include <stdexcept>

namespace engine::render {
// Own the encoder for exactly one pass. The caller owns submission so an
// exception closes the encoder without committing a partially recorded step.
template <class Encoder, class Record> inline void withEncoder( Encoder encoder, Record&& record ) {
	if ( !encoder )
		throw std::runtime_error( "Metal command encoder unavailable" );
	struct End {
		id<MTLCommandEncoder> encoder;
		~End() noexcept { [encoder endEncoding]; }
	} end{ encoder };
	record( encoder );
}
} // namespace engine::render
#endif
