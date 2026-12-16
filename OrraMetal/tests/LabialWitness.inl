// Source positions in cm read from the original NM/NP mouth on the MS01
// registration. Both wet margins, both adjoining skin returns, two centre
// controls. The additional six sites verify opposing upper crest and trough
// pairs and preserve both lower flanks, including the independently
// projected normals. The expected offsets were calculated outside the runtime.
struct LabialWitness {
	struct Sample {
		unsigned row, material;
		V3 rawCm, fittedCm;
		V3 sourceNormal{}, fittedNormal{};
	};
	std::array<Sample, 14> expected{ {
		{ 76512, 13, V3{ 7.808270931f, -1.910896778f, 148.725372314f },
		  V3{ 7.809791088f, -1.910896778f, 148.744369507f } },
		{ 37266, 11, V3{ 7.743957520f, -1.916636944f, 148.859603882f },
		  V3{ 7.742351532f, -1.916636944f, 148.841003418f } },
		{ 90651, 13, V3{ 7.826308727f, -1.902393579f, 148.879135132f },
		  V3{ 7.824788570f, -1.902393579f, 148.860137939f } },
		{ 68168, 13, V3{ 7.808269501f, 1.910897017f, 148.725372314f },
		  V3{ 7.809789658f, 1.910897017f, 148.744369507f } },
		{ 14791, 11, V3{ 7.743957520f, 1.916636705f, 148.859619141f },
		  V3{ 7.742352009f, 1.916636705f, 148.841018677f } },
		{ 114384, 13, V3{ 7.826312065f, 1.902390480f, 148.879135132f },
		  V3{ 7.824791908f, 1.902390480f, 148.860137939f } },
		{ 84918, 13, V3{ 8.487388611f, 0.000000009f, 148.963088989f },
		  V3{ 8.487388611f, 0.000000009f, 148.963088989f } },
		{ 95854, 13, V3{ 8.603549004f, -0.000000131f, 149.106018066f },
		  V3{ 8.603549004f, -0.000000131f, 149.106018066f } },
		{ 76860, 13, V3{ 8.895244598f, -0.797940254f, 149.490310669f },
		  V3{ 8.892269135f, -0.797290266f, 149.493392944f },
		  V3{ 0.690501273f, -0.169450179f, -0.703203082f },
		  V3{ 0.710641349f, 0.066284317f, -0.700425020f } },
		{ 104917, 13, V3{ 8.897993088f, -0.844553590f, 149.503128052f },
		  V3{ 8.902418137f, -0.845453560f, 149.498870850f },
		  V3{ 0.713218212f, -0.124783367f, -0.689745605f },
		  V3{ 0.643639761f, -0.025966843f, -0.764888023f } },
		{ 78746, 13, V3{ 8.645747185f, -0.934222162f, 148.735473633f },
		  V3{ 8.641547203f, -0.932097137f, 148.730880737f },
		  V3{ 0.634789228f, -0.330440223f, 0.698463917f },
		  V3{ 0.567593374f, -0.493372865f, 0.659106157f } },
		{ 129641, 13, V3{ 8.932776451f, 0.829285562f, 149.538436890f },
		  V3{ 8.929251671f, 0.828510582f, 149.541259766f },
		  V3{ 0.769921303f, 0.175732017f, -0.613465190f },
		  V3{ 0.797033278f, -0.061978203f, -0.600746827f } },
		{ 70724, 13, V3{ 8.937493324f, 0.859508276f, 149.553405762f },
		  V3{ 8.940567970f, 0.860258281f, 149.551086426f },
		  V3{ 0.784219444f, 0.186297327f, -0.591855824f },
		  V3{ 0.822715441f, 0.040723508f, -0.566992986f } },
		{ 123958, 13, V3{ 8.627913475f, 0.929337084f, 148.754577637f },
		  V3{ 8.631313324f, 0.931087077f, 148.758071899f },
		  V3{ 0.651179552f, 0.338532627f, 0.679235518f },
		  V3{ 0.551208929f, 0.271191918f, 0.789065078f } }
	} };
	std::array<const Vertex*, 14> bound{};
	const LipWitness& lips;
	static bool matches( const Sample& s, const Vertex& v ) {
		return v.uv.w == 4 && v.p.w == s.material && v.uv.z == s.row &&
			   simd_distance( v.p.xyz, s.fittedCm ) < .000035f &&
			   ( simd_length_squared( s.fittedNormal ) == 0.f ||
				 simd_distance( v.n.xyz, s.fittedNormal ) < .0006f );
	}
	explicit LabialWitness( const LipWitness& input ) : lips( input ) {
		for ( const auto& v : input.nell.mesh.vertices ) {
			if ( v.uv.w != 4 || ( v.p.w != 11 && v.p.w != 13 ) )
				continue;
			for ( size_t i = 0; i < expected.size(); ++i ) {
				const auto& s = expected[i];
				if ( v.uv.z != s.row )
					continue;
				require( matches( s, v ), "Wrong labial surface or incomplete UV weld" );
				bound[i] = &v;
			}
		}
		for ( size_t i = 0; i < expected.size(); ++i ) {
			const auto& s = expected[i];
			require( bound[i] != nullptr, "Absent labial site" );
			Vertex wrong = *bound[i];
			if ( simd_length_squared( s.fittedNormal ) > 0.f ) {
				wrong.n.xyz = s.sourceNormal;
				require( !matches( s, wrong ), "Labial relief with original normal accepted" );
				wrong.n.xyz = 2.f * s.sourceNormal - s.fittedNormal;
				require( !matches( s, wrong ), "Inverted labial relief normal accepted" );
				wrong = *bound[i];
			}
			wrong.p.xyz = s.rawCm;
			const bool central = s.rawCm.y > -.1f && s.rawCm.y < .1f;
			require( matches( s, wrong ) == central, "Missing lip relief accepted" );
			wrong.p.xyz = 2.f * s.rawCm - s.fittedCm;
			require( matches( s, wrong ) == central, "Inverted lip relief accepted" );
			wrong.p.w = 5;
			require( !matches( s, wrong ), "Oral lining treated as lip" );
		}
	}
	void pose( const FacePose& pose, int t ) const {
		const auto& nell = lips.nell;
		for ( size_t i = 0; i < expected.size(); ++i ) {
			const auto& s = expected[i];
			const auto& v = *bound[i];
			const auto delta = quietDelta( listeningKey( t ), [&]( int k ) {
				return nell.samples.at( k * nell.stride + s.row );
			} );
			const auto range = nell.faceMap.at( size_t( &v - nell.mesh.vertices.data() ) );
			V3 unused{};
			const auto unturned = flexSite( pose, range, nell.fields.data(), s.rawCm, delta, false, unused );
			const auto final = lips.local( v, pose, t );
			require( simd_distance( final - unturned, s.fittedCm - s.rawCm ) < .00006f,
					 "Rest relief absent or doubled in loaded motion", t );
		}
	}
};
