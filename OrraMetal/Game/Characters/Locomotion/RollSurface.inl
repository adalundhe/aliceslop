// The pressure journal and contact policy see the same geometry. No slip
// diagnostic enters the support decision or the velocity controller.
struct RollSurface {
	enum Site : uint8_t { Seat, Lumbar, Thorax, Rib, Scapula, Left, Right, Count };

	player::FloorCatch site[Count + 1]{};
	unsigned age = 0;
	uint8_t loaded = 0;
	bool approaching = false;
	uint8_t request( unsigned next ) const {
		if ( age + 1 != next )
			return 0;
		const auto bit = []( unsigned i ) { return 1u << i; };
		unsigned result = 0;
		if ( loaded & bit( Count ) )
			result |= 4;
		if ( loaded & bit( Seat ) )
			result |= 16;
		if ( loaded & ( bit( Lumbar ) | bit( Thorax ) | bit( Rib ) | bit( Scapula ) ) )
			result |= 32;
		if ( loaded & ( bit( Left ) | bit( Right ) ) )
			result |= 64;
		return uint8_t( result );
	}
	void compare( const RollSurface& old ) {
		if ( old.age + 1 != age || !old.age )
			return;
		for ( unsigned i = 0; i <= Count; ++i ) {
			const auto b = uint8_t( 1u << i );
			const bool heel = i == Count;
			if ( heel )
				approaching = site[i].arrived( old.site[i] );
			const bool holding = ( old.loaded & b ) != 0 || ( heel && old.approaching );
			if ( site[i].closing( old.site[i], holding, heel ) )
				loaded |= b;
		}
	}
	void visit( const auto& add ) const {
		add( age );
		add( unsigned( loaded ) );
		add( approaching );
		for ( const auto& p : site )
			p.visit( add );
	}
	static RollSurface measure( const Rig& rig, const City& city, unsigned age, float floorZ,
								const auto& report ) {
		RollSurface next{};
		next.age = age;
		const auto solved = simd_make_float3( rig.position.xy, floorZ );
		const float c = cosf( rig.yaw ), s = sinf( rig.yaw );
		auto sample = [&]( Site id, unsigned index, FVector bind, float radius ) {
			const auto& bone = rig.bones[index];
			const auto p = FaceDrive::at( bone, bind );
			V2 centre{ float( p.X * c - p.Y * s ), float( p.Y * c + p.X * s ) };
			const auto site =
				simd_make_float3( rig.position.xy + centre, rig.position.z + float( p.Z ) - radius );
			auto& touch = next.site[id];
			touch = player::FloorCatch::probe( city, solved, site );
			if ( !touch.valid )
				return;
			report( id, bone, centre, touch, c, s, radius );
		};
		sample( Seat, 0, hipCentre, 13.4f );
		sample( Lumbar, 16, waist + Orra::FYardSpine::RestAt( 5 ), 11.2f );
		sample( Thorax, 17, waist + Orra::FYardSpine::RestAt( 10 ), 11.4f );
		sample( Rib, 1, rib, 12.8f );
		sample( Scapula, 1, { -4., 0., 130. }, 11.f );
		sample( Left, 3, { -1., -15.75, 135.6 }, 7.9f );
		sample( Right, 6, { -1., 15.75, 135.6 }, 7.9f );
		// Evaluate the authored material station on the committed dual-quaternion
		// pose, including the exported blend and current deformation. A knuckle
		// grazing the ground cannot stand in for an upward-facing heel.
		const auto& glove = rig.hands.side[0];
		const auto& data = resources::NellPalm::HeelLeft.data;
		if ( data.field < 26 && data.wristShare16 <= 65535u ) {
			const HandBind blend{ 0, 0, 20, 0, static_cast<unsigned short>( data.wristShare16 ), 0 };
			const auto gain = glove.gain[data.field / 4][data.field % 4];
			const V3 station = handPoint( handBlend( glove, blend ), data.bindCm + gain * data.deltaCm );
			auto digit = [&]( unsigned i ) {
				const auto p = OrraGlove::Bones[0][i][1].Head;
				return handPoint( glove.bone[4 * i + 1], V3{ float( p.X ), float( p.Y ), float( p.Z ) } );
			};
			const V3 wrist = handPoint( glove.bone[0], V3{ 8.015f, -26.673f, 88.668f } );
			const auto normal = simd_cross( digit( 2 ) - wrist, digit( 1 ) - digit( 4 ) );
			if ( normal.z > .9f * simd_length( normal ) ) {
				const V3 point = rig.position +
								 V3{ station.x * c - station.y * s, station.y * c + station.x * s, station.z };
				next.site[Count] = player::FloorCatch::probe( city, solved, point );
			}
		}
		return next;
	}
};
