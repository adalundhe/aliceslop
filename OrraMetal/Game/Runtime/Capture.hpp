#pragma once
#import <AVFoundation/AVFoundation.h>
#import <Metal/Metal.h>
#include "Engine/Core/MovieColor.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Audio/Sound.hpp"
#include "Game/Runtime/RecordingTime.hpp"
#include "Game/Runtime/Shot.hpp"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <system_error>
#include <thread>
#include <vector>

// Each 1/60 s step supplies the final BGRA surface and its listener state.
// Export owns its own seeded mixer. It never opens or samples a live device.
namespace orra {
class Movie {
public:
	static constexpr int rate = recording::fps;

private:
	static constexpr int sampleRate = int( ambience::rate ), samplesPerFrame = sampleRate / rate;
	static_assert( samplesPerFrame * rate == ambience::rate );
	AVAssetWriter* writer = nil;
	AVAssetWriterInput *track = nil, *audio = nil;
	AVAssetWriterInputPixelBufferAdaptor* frames = nil;
	AVAudioPCMBuffer* samples = nil;
	std::optional<MovieColor> h264;
	std::optional<SoundDSP> dsp;
	SoundDSP::Output audioStats;
	NSURL *working = nil, *destination = nil;
	int width = 0, height = 0;
	int64_t count = 0;
	std::vector<SoundMix> tape;
	size_t audioIndex = 0;
	static void check( bool ok, const char* text, NSError* error = nil ) {
		if ( !ok )
			throw std::runtime_error(
				std::string( text ) +
				( error ? " — " + std::string( error.localizedDescription.UTF8String ) : "" ) );
	}
	struct Buffer {
		CVPixelBufferRef data = nullptr;
		CMSampleBufferRef sound = nullptr;
		~Buffer() {
			if ( data )
				CVPixelBufferRelease( data );
			if ( sound )
				CFRelease( sound );
		}
	};
	// The two encoders admit input at different times. While one is
	// back-pressured, supply the other from the small, fixed listener tape.
	void waitFor( AVAssetWriterInput* input, const char* failure ) {
		auto until = std::chrono::steady_clock::now() + std::chrono::seconds( 25 );
		while ( !input.readyForMoreMediaData ) {
			if ( input == track && audioIndex < tape.size() && audio.readyForMoreMediaData ) {
				pumpAudio();
				continue;
			}
			check( writer.status == AVAssetWriterStatusWriting && std::chrono::steady_clock::now() < until,
				   failure, writer.error );
			std::this_thread::sleep_for( std::chrono::milliseconds( 2 ) );
		}
	}
	void openAudio( bool master ) {
		AVAudioFormat* format = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:sampleRate channels:2];
		check( format.formatDescription, "Movie audio format unavailable" );
		samples = [[AVAudioPCMBuffer alloc] initWithPCMFormat:format frameCapacity:samplesPerFrame];
		check( samples.floatChannelData, "Movie audio allocation" );
		samples.frameLength = samplesPerFrame;
		NSDictionary* settings;
		if ( master )
			settings = @{
				AVFormatIDKey : @( kAudioFormatLinearPCM ),
				AVSampleRateKey : @( sampleRate ),
				AVNumberOfChannelsKey : @2,
				AVLinearPCMBitDepthKey : @32,
				AVLinearPCMIsFloatKey : @YES,
				AVLinearPCMIsBigEndianKey : @NO,
				AVLinearPCMIsNonInterleaved : @NO
			};
		else
			settings = @{
				AVFormatIDKey : @( kAudioFormatMPEG4AAC ),
				AVSampleRateKey : @( sampleRate ),
				AVNumberOfChannelsKey : @2,
				AVEncoderBitRateKey : @192000
			};
		check( [writer canApplyOutputSettings:settings forMediaType:AVMediaTypeAudio],
			   "Unsupported movie audio format" );
		audio = [AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeAudio
												   outputSettings:settings
												 sourceFormatHint:format.formatDescription];
		check( audio && [writer canAddInput:audio], "Movie audio track unsupported" );
		audio.expectsMediaDataInRealTime = NO;
		[writer addInput:audio];
	}
	void appendAudio( Buffer& b, SoundMix mix ) {
		float* const* channels = samples.floatChannelData;
		check( dsp->Render( mix, channels[0], channels[1], samplesPerFrame, &audioStats ),
			   "Invalid movie audio cue or non-finite sample" );
		CMTime start = CMTimeMake( audioIndex * samplesPerFrame, sampleRate );
		check( !CMAudioSampleBufferCreateWithPacketDescriptions( nullptr, nullptr, false, nullptr, nullptr,
																 samples.format.formatDescription,
																 samplesPerFrame, start, nullptr, &b.sound ),
			   "Movie audio sample allocation" );
		// Core Media copies both planes before the mixer reuses its buffer.
		check( !CMSampleBufferSetDataBufferFromAudioBufferList( b.sound, nullptr, nullptr, 0,
																samples.audioBufferList ) &&
				   !CMSampleBufferSetDataReady( b.sound ),
			   "Movie audio sample copy" );
		bool ok = [audio appendSampleBuffer:b.sound];
		check( ok, "Failed to encode audio", writer.error );
	}

	void pumpAudio() {
		while ( audioIndex < tape.size() && audio.readyForMoreMediaData ) {
			@autoreleasepool {
				Buffer packet;
				appendAudio( packet, tape[audioIndex] );
				if ( ++audioIndex == tape.size() )
					[audio markAsFinished];
			}
		}
	}

public:
	Movie() = default;
	Movie( const Movie& ) = delete;
	Movie& operator=( const Movie& ) = delete;
	~Movie() {
		if ( writer.status == AVAssetWriterStatusWriting )
			[writer cancelWriting];
		if ( working )
			[[NSFileManager defaultManager] removeItemAtURL:working error:nil];
	}
	void open( const std::string& filename, int w, int h, std::vector<SoundMix> cues, NSString* receipt,
			   const SoundProfile& profile ) {
		check( !cues.empty() && cues.size() <= recording::maxFrames, "Invalid listener tape length" );
		for ( auto cue : cues )
			check( cue.live, "Missing listener input" );
		dsp.emplace( profile );
		tape = std::move( cues );
		namespace fs = std::filesystem;
		auto path = fs::absolute( filename );
		bool master = path.extension() == ".mov";
		check( master || path.extension() == ".mp4", "Specify .mp4 (H.264) or .mov (ProRes 422 HQ)" );
		check( !writer && w > 0 && h > 0 && w % 2 == 0 && h % 2 == 0,
			   "Movie dimensions must be positive and even" );
		check( !fs::exists( path ), "Movie destination already exists. Choose a new name." );
		fs::create_directories( path.parent_path() );
		destination = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path.c_str()]];
		NSString* temp =
			[NSString stringWithFormat:@".%@.%@", NSUUID.UUID.UUIDString, destination.lastPathComponent];
		working = [destination.URLByDeletingLastPathComponent URLByAppendingPathComponent:temp];
		NSError* err = nil;
		width = w;
		height = h;
		writer = [[AVAssetWriter alloc] initWithURL:working
										   fileType:master ? AVFileTypeQuickTimeMovie : AVFileTypeMPEG4
											  error:&err];
		check( writer, "Movie writer", err );
		check( receipt.length, "Missing capture identifiers" );
		AVMutableMetadataItem* note = [AVMutableMetadataItem metadataItem];
		note.identifier = AVMetadataCommonIdentifierDescription;
		note.dataType = (__bridge NSString*)kCMMetadataBaseDataType_UTF8;
		note.value = receipt;
		writer.metadata = @[ note ];
		NSDictionary* color = @{
			AVVideoColorPrimariesKey : AVVideoColorPrimaries_ITU_R_709_2,
			AVVideoTransferFunctionKey : AVVideoTransferFunction_ITU_R_709_2,
			AVVideoYCbCrMatrixKey : AVVideoYCbCrMatrix_ITU_R_709_2
		};
		NSMutableDictionary* settings = [@{
			AVVideoWidthKey : @( w ),
			AVVideoHeightKey : @( h ),
			AVVideoColorPropertiesKey : color,
			AVVideoCodecKey : master ? AVVideoCodecTypeAppleProRes422HQ : AVVideoCodecTypeH264
		} mutableCopy];
		if ( !master )
			settings[AVVideoCompressionPropertiesKey] = @{
				AVVideoAverageBitRateKey :
					@( std::clamp( int64_t( w ) * h * 24, int64_t( 8000000 ), int64_t( 180000000 ) ) ),
				AVVideoExpectedSourceFrameRateKey : @( rate ),
				AVVideoMaxKeyFrameIntervalKey : @( rate ),
				AVVideoProfileLevelKey : AVVideoProfileLevelH264HighAutoLevel
			};
		check( [writer canApplyOutputSettings:settings forMediaType:AVMediaTypeVideo],
			   "Unsupported video format" );
		track = [AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:settings];
		track.expectsMediaDataInRealTime = NO;
		if ( !master )
			h264.emplace( w, h );
		const OSType format = master ? kCVPixelFormatType_32BGRA : MovieColor::format;
		frames = [AVAssetWriterInputPixelBufferAdaptor
			assetWriterInputPixelBufferAdaptorWithAssetWriterInput:track
									   sourcePixelBufferAttributes:@{
										   (id)kCVPixelBufferPixelFormatTypeKey : @( format ),
										   (id)kCVPixelBufferWidthKey : @( w ),
										   (id)kCVPixelBufferHeightKey : @( h ),
										   (id)kCVPixelBufferIOSurfacePropertiesKey : @{}
									   }];
		check( [writer canAddInput:track], "Movie track unsupported" );
		[writer addInput:track];
		openAudio( master );
		bool ok = [writer startWriting];
		check( ok, "Cannot start movie", writer.error );
		[writer startSessionAtSourceTime:kCMTimeZero];
		check( frames.pixelBufferPool, "Video pool unavailable", writer.error );
	}
	void append( id<MTLTexture> color, SoundMix mix ) {
		if ( size_t( count ) >= tape.size() || mix != tape[count] )
			throw std::runtime_error( "Listener diverged from replay at output frame " +
									  std::to_string( count ) );
		pumpAudio();
		check( color.width == NSUInteger( width ) && color.height == NSUInteger( height ) &&
				   color.pixelFormat == MTLPixelFormatBGRA8Unorm,
			   "Movie source format changed" );
		waitFor( track, "Video encoder stalled" );
		Buffer b;
		check( CVPixelBufferPoolCreatePixelBuffer( nullptr, frames.pixelBufferPool, &b.data ) ==
				   kCVReturnSuccess,
			   "Video allocation" );
		const MTLRegion region = MTLRegionMake2D( 0, 0, width, height );
		if ( h264 ) {
			[color getBytes:h264->bgra() bytesPerRow:h264->rowBytes() fromRegion:region mipmapLevel:0];
			// Hash only the visible, tightly packed surface already read by the encoder.
			if ( std::getenv( "ORRA_TRACE_BGRA" ) ) {
				ShotDigest digest;
				CC_SHA256( h264->bgra(), CC_LONG( h264->rowBytes() * height ), digest.data() );
				fprintf( stderr, "BGRA %lld ", (long long)count );
				for ( auto byte : digest )
					fprintf( stderr, "%02x", unsigned( byte ) );
				fputc( '\n', stderr );
			}
			h264->write( b.data );
		} else {
			check( CVPixelBufferLockBaseAddress( b.data, 0 ) == kCVReturnSuccess, "Video lock" );
			[color getBytes:CVPixelBufferGetBaseAddress( b.data )
				bytesPerRow:CVPixelBufferGetBytesPerRow( b.data )
				 fromRegion:region
				mipmapLevel:0];
			check( CVPixelBufferUnlockBaseAddress( b.data, 0 ) == kCVReturnSuccess, "Video unlock" );
		}
		bool ok = [frames appendPixelBuffer:b.data withPresentationTime:CMTimeMake( count, rate )];
		check( ok, "Failed to encode frame", writer.error );
		++count;
	}
	int64_t written() const { return count; }
	void finish( NSString* receipt, const Shot::Storage& storage ) {
		check( count > 0 && size_t( count ) == tape.size(), "Incomplete movie or listener tape" );
		[track markAsFinished];
		while ( audioIndex < tape.size() ) {
			waitFor( audio, "Audio encoder stalled" );
			pumpAudio();
		}
		check( !audioStats.failed.load() && audioStats.commands.load() &&
				   audioStats.frames.load() == uint64_t( count ) * samplesPerFrame,
			   "Incomplete spatial audio rendering" );
		fprintf( stderr, "Recorded audio %llu stereo frames, %llu spatial commands, peak %.8f\n",
				 static_cast<unsigned long long>( audioStats.frames.load() ),
				 static_cast<unsigned long long>( audioStats.commands.load() ), audioStats.peak.load() );
		[writer endSessionAtSourceTime:CMTimeMake( count, rate )];
		dispatch_semaphore_t ready = dispatch_semaphore_create( 0 );
		[writer finishWritingWithCompletionHandler:^{
		  dispatch_semaphore_signal( ready );
		}];
		check( !dispatch_semaphore_wait( ready, dispatch_time( DISPATCH_TIME_NOW, 60 * NSEC_PER_SEC ) ),
			   "Timed out writing movie" );
		check( writer.status == AVAssetWriterStatusCompleted, "Incomplete movie", writer.error );
		Shot::seal( receipt, working.fileSystemRepresentation, storage );
		// A destination created during encoding must also survive the commit.
		if ( renamex_np( working.fileSystemRepresentation, destination.fileSystemRepresentation, RENAME_EXCL ) )
			throw std::system_error( errno, std::generic_category(), "Movie could not be published" );
		working = nil;
		fprintf( stderr, "Movie %s, %lld frames at %d fps, %lld stereo frames at %d Hz\n",
				 destination.path.UTF8String, count, rate, count * samplesPerFrame, sampleRate );
	}
};
} // namespace orra
