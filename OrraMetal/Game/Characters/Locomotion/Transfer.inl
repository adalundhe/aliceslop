// Both prints live on the street. First send the free foot behind the
// approaching mass, load that foot, then recover through the other one.
// A contact may arrive later than the end of visual tracking.
struct Transfer {
	balance::Support preparation{ &resources::SupportStep::Nell };
	Footprint feet[2]{}, begin{}, landing{}, returnTo{};
	FVector velocity{};
	uint32_t owner = 0, stroke = 0;
	int side = 0, age = 0, releaseAt = 0, lift = 0, quiet = 0, collect = 0;
	bool spent = false, high = false, chain = false;
	// An active print or its settling tail owns this local integrator.
	// This cache has no authority over geometry, time or admission.
	bool integrating = false;
	// Losing the floor cancels the action. Its two last physical foot
	// targets still belong to the body until locomotion takes them back.
	bool suspended = false;
	// When locomotion inherits the actual prints, blend its separate
	// reach estimate on the same tail as the released transfer.
	float previousReach = 0;
	void transport( V3 old, V3 next, double fraction ) {
		suspended = true;
		const auto offset = FVector{ next.x - old.x, next.y - old.y, 0 } * fraction;
		for ( auto& foot : feet )
			foot.mark += offset;
	}
	float width = 0, cross = 0, reach = 0, rise = 0, placement = 0, support = 0;
	float unload = 0, seat = 0, push = 0, lower = 0, backward = 0, open = 0, tip = 0;
	static float glide( float x, float a, float b ) {
		float t = std::clamp( ( x - a ) / ( b - a ), 0.f, 1.f );
		return t * t * t * ( 10.f + t * ( -15.f + 6.f * t ) );
	}
	bool active() const { return suspended || stroke || age > 0 || collect > 0 || chain || catchTick > 0; }
	void visit( const auto& add ) const {
		if ( stroke )
			add( stroke );
		if ( suspended )
			add( suspended );
		if ( previousReach > 0 )
			add( previousReach );
		add( owner );
		add( side );
		add( age );
		add( releaseAt );
		add( lift );
		add( quiet );
		add( collect );
		add( spent );
		add( high );
		if ( age ) {
			add( preparation.state.amount );
			add( preparation.state.seatCm );
		}
		add( chain );
		add( catchTick );
		if ( catchTick ) {
			add( catchLoad );
			add( strokeCm );
		}
		for ( float v : { width, cross, reach, rise, placement, support, unload, seat, push, lower, backward,
						  open, tip } )
			add( v );
		if ( active() ) {
			for ( const auto& p : { feet[0], feet[1], begin, landing, returnTo } ) {
				add( p.mark.X );
				add( p.mark.Y );
				add( p.mark.Z );
				add( p.yaw );
				add( p.pitch );
				add( p.roll );
				add( p.clearance );
			}
			add( velocity.X );
			add( velocity.Y );
		}
	}
	void handoff( Walk& walk, V3 world, double yaw, bool external = false ) {
		if ( !active() )
			return;
		if ( !walk.active() ) {
			walk.placeRest( { world.x, world.y, 0 }, yaw );
			walk.feet[0] = feet[0];
			walk.feet[1] = feet[1];
			walk.begin( Walk::Step::Gather, side, walk.rest[side], .333,
						feet[side].clearance > .04 ? 0. : .064 );
			walk.velocity = velocity;
			if ( external ) {
				previousReach = 1.f;
				integrating = true;
			}
		}
		suspended = false;
		stroke = 0;
		collect = age = quiet = lift = releaseAt = catchTick = 0;
		chain = false;
		velocity = {};
	}
	static bool room( const Footprint& step, const City& city, V3 world ) {
		for ( double run : { -7., 1., 19. } )
			for ( double flank : { -4.6, 4.6 } ) {
				auto end = step.mark + forward( step.yaw ) * run + forward( step.yaw + M_PI_2 ) * flank;
				V3 at{ float( end.X ), float( end.Y ), world.z + 7 };
				if ( std::abs( city.landingFloor( world, at.xy ) - world.z ) > .4f ||
					 simd_distance( city.camera( world + V3{ 0, 0, 7 }, at, 2.35f ), at ) > .15f )
					return false;
			}
		return true;
	}
	static constexpr double bowCm = 3.4;
	// A secondary recovery inherits the distance left by the world
	// transfer. Consider both ends of the tread for a turning heel.
	void collectOther( Footprint end ) {
		const auto& heel = feet[1 - side];
		const auto delta = end.mark - heel.mark;
		const auto turn = forward( end.yaw ) - forward( heel.yaw );
		const double span =
			std::max( ( delta + turn * boot::tread[0].x ).Size2D(),
					  ( delta + turn * boot::tread[UE_ARRAY_COUNT( boot::tread ) - 1].x ).Size2D() );
		if ( span <= .16 )
			return;
		side = 1 - side;
		begin = heel;
		returnTo = end;
		returnTo.yaw = heel.yaw + std::remainder( end.yaw - heel.yaw, 2. * M_PI );
		// Limit the outward bow to half the required travel. A full
		// step still uses the original clearance, arc and transfer.
		reach = std::min( 1., span / ( 2. * bowCm ) );
		collect = 1;
	}
	// Rock on the curved tread before swinging. The lifting boot
	// parts from the inside knee, then lowers through the toe pad.
	void swing( const Footprint& from, const Footprint& to, float u, float arc, float span, float swingPitch,
				double scale ) {
		const double s = side ? 1. : -1.;
		auto& foot = feet[side];
		auto previous = foot.mark;
		foot.mark =
			FMath::Lerp( from.mark, to.mark, u ) + forward( from.yaw + M_PI_2 ) * ( s * scale * arc * bowCm );
		foot.yaw = FMath::Lerp( from.yaw, to.yaw, u ) + s * arc * scale * degree * 5.2;
		foot.pitch = FMath::Lerp( from.pitch, to.pitch, u ) + scale * degree * swingPitch;
		foot.roll = FMath::Lerp( from.roll, to.roll, u ) + scale * degree * s * 3.1 * arc;
		foot.clearance = scale * span * arc;
		velocity = ( foot.mark - previous ) / tick;
	}
	// A loss of balance can arrive without prior sight. Keep the original
	// support planted, bring the released boot under the line of impulse,
	// accept weight, then recover through that print. Time in 120 Hz ticks.
	int catchTick = 0;
	float catchLoad = 0, strokeCm = 0;
	void catchStep( const anatomy::BalanceLoss& loss, const City& city, V3 world, FVector origin, double yaw ) {
		if ( !catchTick ) {
			side = loss.foot;
			for ( int i = 0; i < 2; ++i )
				feet[i] = Footprint::listening( i, origin, yaw );
			begin = feet[side];
			const auto delta = forward( yaw ) * loss.cm.x + forward( yaw + M_PI_2 ) * loss.cm.y;
			const double s = side ? 1. : -1.;
			for ( float fraction : { 1.f, .74f, .47f, .22f, 0.f } ) {
				landing = begin;
				landing.mark += delta * fraction;
				landing.yaw += degree * s * fraction * ( 5. + 7. * loss.magnitude );
				auto middle = landing;
				middle.mark =
					( begin.mark + landing.mark ) * .5 + forward( yaw + M_PI_2 ) * ( 3.4 * s * fraction );
				if ( !fraction || ( room( middle, city, world ) && room( landing, city, world ) ) ) {
					reach = fraction;
					break;
				}
			}
			// A trapped foot stays grounded. The trunk still takes the hit.
			if ( !reach )
				return;
			width = 0;
			strokeCm = loss.cm.x * reach;
			catchLoad = loss.magnitude;
			catchTick = 1;
		}
		const float time = catchTick;
		const float out = glide( time, 6, 34 ), home = glide( time, 56, 94 );
		const float arc = 4.f * out * ( 1.f - out ), returnArc = 4.f * home * ( 1.f - home );
		const float depart = glide( time, 1, 16 ) * ( 1.f - glide( time, 18, 34 ) );
		const float recover = glide( time, 48, 65 ) * ( 1.f - glide( time, 73, 94 ) );
		const float sink = glide( time, 12, 37 ) * ( 1.f - glide( time, 43, 71 ) );
		const float span = glide( time, 0, 19 ) * ( 1.f - glide( time, 80, 100 ) );
		const float s = side ? 1.f : -1.f, scale = reach * ( .49f + .51f * catchLoad );
		if ( time <= 48 ) {
			const float lift = strokeCm < 0 ? -12.f : 6.f;
			swing( begin, landing, out, arc, 4.3f + catchLoad * 7.2f, lift * depart + 3.6f * arc * out, reach );
		} else {
			returnTo = Footprint::listening( side, origin, yaw );
			swing( landing, returnTo, home, returnArc, 4.7f + 2.4f * catchLoad, -12.f * recover, reach );
		}
		placement = out * ( 1.f - home );
		support = span * scale;
		rise = ( arc + returnArc ) * scale;
		unload = s * scale * ( depart + .81f * recover );
		seat = s * scale * .59f * sink;
		push = s * scale * .66f * glide( time, 9, 37 ) * ( 1.f - glide( time, 44, 86 ) );
		open = s * scale * .51f * placement;
		lower = scale * ( 2.72f * span + 5.72f * sink + 1.64f * arc + 1.23f * returnArc );
		backward = -.37f * strokeCm * glide( time, 8, 33 ) * ( 1.f - glide( time, 43, 82 ) );
		tip = scale * .75f * glide( time, 22, 38 ) * ( 1.f - glide( time, 43, 61 ) );
		feet[1 - side].pitch = Footprint::listening( 1 - side, origin, yaw ).pitch - degree * 7.1 * tip;
		if ( ++catchTick > 100 ) {
			catchTick = 0;
			velocity = {};
		}
	}
	// A directed action from rest may place one print. A moving
	// start leaves both feet with Walk. A confined stance keeps its
	// upper-body performance but cannot step beyond a tested surface.
	void place( const combat::Sequence& action, const City& city, V3 world, FVector origin, double yaw ) {
		if ( !stroke ) {
			const auto step = action.trajectory().plantCm;
			side = step.y > 0;
			for ( int i = 0; i < 2; ++i )
				feet[i] = Footprint::listening( i, origin, yaw );
			begin = feet[side];
			const auto delta = forward( yaw ) * step.x + forward( yaw + M_PI_2 ) * step.y;
			for ( float scale : { 1.f, .72f, .45f, .22f, 0.f } ) {
				landing = begin;
				landing.mark += delta * scale;
				landing.yaw += degree * action.trajectory().openDeg * scale;
				auto middle = landing;
				middle.mark = ( begin.mark + landing.mark ) * .5 +
							  forward( yaw + M_PI_2 ) * ( ( side ? 3.4 : -3.4 ) * scale );
				if ( !scale || !action.trajectory().swingCm ||
					 ( room( landing, city, world ) && room( middle, city, world ) ) ) {
					reach = scale;
					break;
				}
			}
			stroke = action.stroke;
			width = seat = push = lower = backward = open = 0;
		}
		const auto v = combat::support( action );
		const auto& style = action.trajectory();
		const float swingScale = reach * std::min( 1.f, style.swingCm / 6.f );
		swing( begin, landing, v.fraction, v.lift, std::max( 6.f, style.swingCm ), v.pitch, swingScale );
		placement = v.fraction;
		rise = swingScale * v.lift;
		support = reach * v.weight;
		unload = ( side ? 1.f : -1.f ) * swingScale * v.unload;
		tip = reach * v.tip;
		feet[1 - side].pitch =
			Footprint::listening( 1 - side, origin, yaw ).pitch - degree * style.rockDeg * tip;
	}
	// The first physical outcome fixes this print's release time. A
	// clipped sound, another caller or a later poll cannot change it.
	int recovery( const Perception& cue, const combat::Sequence& action,
				  const impact::Events& contacts ) const {
		const bool same = owner && cue.target == owner;
		bool body = same && cue.contact > 0.f;
		bool weight = same && cue.press > 0.f;
		for ( const auto& e : contacts ) {
			if ( e.hit.source != owner || e.hit.recipient != impact::nell || !e.response.transfer.moving() )
				continue;
			body = true;
			weight = weight || e.hit.shape.action == impact::Action::Pin || Perception::heavy( e.response );
		}
		const bool turn = owner && action.id == owner && action.received( cue );
		weight |= turn && cue.guardImpact.broken;
		if ( !body && !weight && !turn )
			return 0;
		return high ? ( weight ? 77 : 27 ) : 18;
	}
	void step( const Perception& cue, const attention::Notice& notice, const City& city, V3 world, double yaw,
			   const anatomy::BalanceLoss& loss, bool available, const combat::Sequence& action,
			   const impact::Events& contacts ) {
		// A brief gap cannot replay a transfer already in flight. A
		// settled print may start a fresh response on reacquisition.
		const bool finishing = active() && notice.remembered == owner;
		if ( spent && !finishing && ( notice.warning < .011f || notice.subject != owner ) )
			spent = false;
		const bool close = notice.warning > .048f && cue.breadth > preparation.base->data.beginBreadth &&
						   notice.interest > 0.f && cue.contact == 0;
		const bool launch = action.phase == combat::Sequence::Phase::Play && action.age == 1;
		// A held warning rearms only on loss of sight or a different
		// owner. An unavailable step can start once space returns.
		const bool request = available && ( launch || loss.foot >= 0 || ( close && !spent ) );
		if ( !integrating && !request )
			return;
		integrating = true;
		const FVector origin{ world.x, world.y, 0 };
		if ( available && ( catchTick || ( !active() && loss.foot >= 0 ) ) ) {
			catchStep( loss, city, world, origin, yaw );
			if ( catchTick || loss.foot < 0 )
				return;
		}
		if ( stroke && ( !available || stroke != action.stroke || !combat::directed( action.move ) ) ) {
			stroke = 0;
			velocity = {};
		}
		if ( available && ( stroke || ( !active() && launch ) ) ) {
			place( action, city, world, origin, yaw );
			return;
		}
		// Finish a short trailing step after an involuntary translation.
		// The next incoming side can use the grounded foot immediately.
		if ( collect && available ) {
			const float u = glide( collect, 5, 31 ), a = 4.f * u * ( 1.f - u );
			swing( begin, returnTo, u, a, 3.1f, -6.7f * a, reach );
			// The supporting side accepts weight before the boot clears.
			// Retain more of this transfer than the small unweighted arc.
			const float load = std::sqrt( reach );
			support = load * glide( collect, 0, 12 ) * ( 1.f - glide( collect, 27, 43 ) );
			unload = ( side ? load : -load ) * glide( collect, 0, 11 ) * ( 1.f - glide( collect, 18, 36 ) );
			lower = 2.4f * std::abs( unload );
			if ( ++collect > 43 )
				collect = 0;
			return;
		}
		if ( ( !active() || chain ) && close && available && !spent ) {
			owner = notice.subject;
			width = cue.breadth;
			high = notice.overhead > .001f;
			cross = cue.crossing;
			side = balance::freeFoot( cross, cue.arrival );
			spent = true;
			if ( !chain )
				for ( int i = 0; i < 2; ++i )
					feet[i] = Footprint::listening( i, origin, yaw );
			chain = false;
			begin = feet[side];
			const float s = side ? 1.f : -1.f;
			const auto reply = balance::prepare( { width, cross, high } ).run( preparation );
			if ( !reply )
				resources::invalid( "Invalid support profile or approach" );
			const auto& step = reply.value();
			preparation.state = step.load;
			for ( float fraction : { 1.f, .76f, .5f, .26f, 0.f } ) {
				const float scale = step.load.amount * fraction;
				landing = begin;
				landing.mark += forward( yaw ) * ( -step.backCm * scale ) +
								forward( yaw + M_PI_2 ) * ( s * step.sideCm * scale );
				landing.yaw += degree * scale * s * step.turnDeg;
				auto middle = landing;
				middle.mark =
					( begin.mark + landing.mark ) * .5 + forward( yaw + M_PI_2 ) * ( 3.6 * s * scale );
				if ( !fraction || ( room( landing, city, world ) && room( middle, city, world ) ) ) {
					reach = scale;
					break;
				}
			}
			age = 1;
			quiet = lift = releaseAt = 0;
		}
		if ( !active() || !available || chain ) {
			age = lift = releaseAt = collect = catchTick = 0;
			chain = false;
			integrating = false;
			for ( float* p : { &seat, &push, &unload, &support, &lower, &backward, &open, &tip, &placement,
							   &rise, &previousReach } ) {
				*p *= .902f;
				if ( std::abs( *p ) < .0001f )
					*p = 0;
				else
					integrating = true;
			}
			return;
		}
		if ( !releaseAt && ( cue.contact > 0.f || cue.press > 0.f || cue.reply.serial() || contacts.size() ) ) {
			if ( const int wait = recovery( cue, action, contacts ) )
				releaseAt = age + wait;
		}
		quiet = close || cue.press > .01f ? 0 : quiet + 1;
		// Wait for the result. If the gaze loses the caller there is
		// still momentum to absorb. A press holds both soles down.
		if ( !lift && age > 48 && cue.press < .0001f &&
			 ( releaseAt ? age >= releaseAt : quiet > 27 || age > 126 ) ) {
			lift = 1;
			returnTo = Footprint::listening( side, origin, yaw );
		}
		const float t = age, r = lift, s = side ? 1.f : -1.f;
		// Complete the swing in the new frame if a shove is still
		// translating the body. Never pull the weight-bearing boot.
		if ( lift && lift <= 43 )
			returnTo = Footprint::listening( side, origin, yaw );
		float stride = glide( t, 12, 47 ), gather = glide( r, 10, 46 );
		const float away = 4.f * stride * ( 1.f - stride ), home = 4.f * gather * ( 1.f - gather );
		float peel = glide( t, 6, 21 ) * ( 1.f - glide( t, 22, 39 ) );
		float leave = glide( r, 3, 19 ) * ( 1.f - glide( r, 21, 40 ) );
		if ( !lift )
			swing( begin, landing, stride, away, 7.2f + width * 2.8f, -15.f * peel + 5.3f * away * stride,
				   reach );
		else
			swing( landing, returnTo, gather, home, 8.5f, -18.f * leave + 3.f * home * gather, reach );
		placement = stride * ( 1.f - gather );
		rise = reach * ( away + home );
		const float opening = glide( t, 0, 29 ) * ( 1.f - glide( r, 26, 46 ) );
		const float plant = glide( t, 13, 44 ) * ( 1.f - glide( r, 0, 28 ) );
		const float pass = glide( t, 8, 42 ) * ( 1.f - glide( r, 15, 46 ) );
		const float shift = glide( t, 0, 20 ) * ( 1.f - glide( t, 23, 44 ) );
		const float relay = glide( r, 0, 22 ) * ( 1.f - glide( r, 23, 46 ) );
		const auto& load = preparation.state;
		const float magnitude = .43f * load.amount + .57f * reach;
		support = load.amount * glide( t, 0, 17 ) * ( 1.f - glide( r, 30, 46 ) );
		unload = s * reach * ( shift + .80f * relay );
		seat = s * reach * plant;
		push = s * magnitude * pass;
		open = s * magnitude * glide( t, 14, 56 ) * ( 1.f - glide( r, 8, 46 ) );
		lower = magnitude * ( 4.3f * opening + ( high ? 5.9f : 7.2f ) * plant + 2.2f * ( away + home ) );
		backward = reach * ( load.seatCm * plant + 3.9f * pass + 1.9f * home );
		// Keep the front metatarsals on the paving. This is a heel
		// roll around the tread, never a translation of the planted shoe.
		tip = reach * glide( r, 0, 16 ) * ( 1.f - glide( r, 16, 34 ) );
		feet[1 - side].pitch = Footprint::listening( 1 - side, origin, yaw ).pitch - degree * ( 8.5f * tip );
		++age;
		if ( lift && ++lift > 46 ) {
			age = lift = releaseAt = 0;
			velocity = {};
			auto other = Footprint::listening( 1 - side, origin, yaw );
			if ( close && !spent && balance::freeFoot( cue.crossing, cue.arrival ) != side )
				chain = true;
			else
				collectOther( other );
		}
	}
	void project( FVector origin, double yaw, FVector ( &target )[2], FQuat ( &sole )[2],
				  FQuat& pelvis ) const {
		if ( active() )
			for ( int i = 0; i < 2; ++i ) {
				FVector p;
				FQuat q;
				feet[i].target( origin, yaw, p, q );
				// Every planted sole owns its print through a transfer.
				target[i] = p;
				sole[i] = q;
			}
		if ( support > 0 || std::abs( open ) > .00001f ) {
			pelvis = FRotator( -2.34f * support - 2.82f * std::abs( unload ), 17.7f * push - 5.32f * unload,
							   -4.2f * unload + 3.1f * seat )
						 .Quaternion() *
					 pelvis;
		}
	}
} transfer;
