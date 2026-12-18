// Mason. Reuse the same setback query as the moving canopy, including
// its unplanted corners. The crown never creates a collision canopy.
#include "Game/City/Rootwork.inl"
void avenueTree( const City::Forecourt& court, int range ) {
	const auto tree = yew::Tree::avenue( origin, court );
	if ( !tree )
		return;
	const auto shape = mesh.indices.size(), base = mesh.vertices.size();
	tree->appendPlane( mesh, range, [&]( V3 p, V3 n, V3 colour, bool wood ) {
		return vertex( tree->world + p, n, colour, wood ? Wood : District );
	} );
	if ( range < 2 ) {
		// The first bole vertex is the shaded centre of the basal ring.
		// Read its actual colour before appending any further vertices.
		Rootwork pit( mesh, *tree, mesh.vertices.at( base ).c.xyz, range == 0 );
		pit.roots();
		meshSolid( shape, court.centre() + V3{ 0, 0, 200 }, { 84, 84, 400 }, 0, Wood );
		pit.surround();
	}
}
