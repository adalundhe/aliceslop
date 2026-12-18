#pragma once
#ifdef __OBJC__
#include "Engine/Streaming/ShaderPipelineStreamer.hpp"
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace engine::streaming {
// A required program is resolved in the session's tier-zero cache. Scene
// modules borrow this owner during setup and retain only resident states.
class ResidentPrograms {
	id<MTLDevice> gpu_;

protected:
	using State = PsoState;
	std::string library;

	template <class Result> static void require( const Result& result, const std::string& name ) {
		if ( !result )
			throw std::runtime_error( name + " " + streamErrorName( result.error() ) );
	}

public:
	using Constant = FunctionConstantSpec;
	using Constants = std::vector<Constant>;
	ShaderPipelineStreamer stream;

	ResidentPrograms( id<MTLDevice> gpu, id<MTLLibrary> shaders, const ShaderStreamerConfig& config,
					  std::string name )
		: gpu_( gpu ), library( std::move( name ) ) {
		if ( gpu == nil || shaders == nil || shaders.device != gpu || library.empty() )
			throw std::runtime_error( "Programs require a named library for the active Metal device" );
		require( stream.initialize( gpu, config ), "ShaderPipelineStreamer" );
		require( stream.registerLibrary( library, shaders ), library );
	}

	id<MTLDevice> device() const { return gpu_; }

	id<MTLComputePipelineState> compute( NSString* name, const Constants& values = {} ) {
		ComputePsoDesc desc;
		desc.libraryName = library;
		if ( !name.length )
			throw std::runtime_error( "Empty compute function name" );
		desc.functionName = name.UTF8String;
		desc.constants = values;
		auto handle = stream.compileTier0Compute( desc );
		require( handle, desc.functionName );
		const auto result = stream.resolveCompute( handle.value() );
		if ( result.state != State::Resident || !result.pipeline )
			throw std::runtime_error( "Nonresident compute pipeline " + desc.functionName );
		return result.pipeline;
	}

	id<MTLComputePipelineState> request( NSString* name, std::string* errorOut, const Constants& values = {} ) {
		try {
			return compute( name, values );
		} catch ( const std::runtime_error& problem ) {
			if ( errorOut )
				*errorOut = problem.what();
			return nil;
		}
	}
};
} // namespace engine::streaming
#endif
